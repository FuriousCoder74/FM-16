#include "debug.hpp"
namespace fm::debug {
using std::runtime_error;
using std::to_string;

string decode(Addr pc, Word word, Word ext) {
    unsigned op = word >> 10, a = (word >> 6) & 15, b = (word >> 2) & 15, mode = word & 3;
    int displacement = int16_t(ext);
    Addr target = pc + 4 + 2 * displacement;
    if (!instructionWords(word) || (op == CAS && ext > 15) || (op == INT && ext >= 240) ||
        (formats[op] == Format::rel && !code(target)))
        return ".word 0x" + hex(word, 4) + " (invalid)";
    string name = mnemonics[op], reg = "R" + to_string(a), ptr = "[R" + to_string(b) + "]";
    switch (formats[op]) {
    case Format::none:
        return name;
    case Format::reg:
        return name + " " + reg;
    case Format::math:
        if (mode)
            name += ".S";
        [[fallthrough]];
    case Format::rr:
        return name + " " + reg + ", R" + to_string(b);
    case Format::imm:
        return name + " " + reg + ", " + to_string(ext);
    case Format::mem:
        return name + " " + reg + ", " + ptr + (mode ? ", " + to_string(displacement) : "");
    case Format::ptr:
        return name + " " + ptr;
    case Format::cas:
        return name + " " + reg + ", " + ptr + ", R" + to_string(ext);
    case Format::rel:
        return name + " 0x" + hex(target);
    case Format::signal:
        return name + " " + to_string(b) + ", " + to_string(ext);
    default:
        return name + " " + to_string(ext);
    }
}

Instruction Session::instruction(Addr p) const {
    if (!code(p))
        throw runtime_error("expected aligned code address");
    Instruction row{p, 2};
    const Byte *raw = &m.mem[p];
    if (p < ROM && !map.program.empty()) {
        if (p >= map.program.size())
            throw runtime_error("outside mapped program");
        if (!m.fetchedProgram || m.unlocked)
            raw = &map.program[p];
        else if (!verified && !map.matches(m))
            throw runtime_error("stale loaded PRAM");
        auto it = map.lines.find(p);
        if (it == map.lines.end())
            throw runtime_error("not an instruction or data boundary");
        row.source = &it->second;
        if (map.labels.contains(p))
            row.symbol = map.labels.at(p);
        if (row.source->kind == "data") {
            row.size = row.source->bytes;
            row.word = row.size == 1 ? raw[0] : read(raw);
            row.text = ".data " + to_string(row.size) + " bytes";
            return row;
        }
    } else {
        for (auto &[name, loc] : legacy)
            if (loc == p) {
                row.symbol = name;
                break;
            }
    }
    row.word = read(raw);
    if (instructionWords(row.word) == 2) {
        if (!code(p + 2)) {
            row.text = ".word 0x" + hex(row.word, 4) + " (truncated)";
            return row;
        }
        row.size = 4;
        row.extension = read(raw + 2);
    }
    row.text = decode(p, row.word, row.extension);
    return row;
}

Condition::Condition(const string &expr) : expression(expr) {
    if (expr.empty())
        return;
    auto pos = expr.find_first_of("=!<>");
    if (pos == string::npos || expr.size() > 96)
        throw runtime_error("expected a simple comparison");
    string lhs = expr.substr(0, pos);
    op = expr.substr(pos, expr[pos + 1] == '=' ? 2 : 1);
    if (op != "==" && op != "!=" && op != ">" && op != ">=" && op != "<" && op != "<=")
        throw runtime_error("invalid comparison");
    auto rhs = number(expr.substr(pos + op.size()));
    if (rhs > 65535)
        throw runtime_error("expected 16-bit constant");
    value = Word(rhs);
    if (lhs.starts_with("r") || lhs.starts_with("R")) {
        auto r = number(lhs.substr(1));
        if (r > 15)
            throw runtime_error("invalid register");
        field = Register;
        index = Addr(r);
    } else if (lhs.ends_with("]") && (lhs.starts_with("byte[") || lhs.starts_with("word["))) {
        field = lhs[0] == 'b' ? ByteAt : WordAt;
        index = memory(number(lhs.substr(5, lhs.size() - 6)), field == ByteAt ? 1 : 2);
        if (field == WordAt && index % 2)
            throw runtime_error("unaligned word");
    } else {
        static const std::map<string, Word> flags{
            {"Z", Z}, {"N", N}, {"C", C}, {"V", V}, {"IE", IE}};
        if (!flags.contains(lhs))
            throw runtime_error("unknown condition operand");
        field = Flag;
        index = flags.at(lhs);
    }
}
bool Condition::matches(const Machine &m, int core) const {
    auto &c = m.cpu[core];
    if (field == Always)
        return true;
    Word x = field == Register ? c.r[index]
             : field == Flag   ? bool(c.flags & index)
             : field == ByteAt ? m.mem[index]
                               : read(&m.mem[index]);
    if (op == "==")
        return x == value;
    if (op == "!=")
        return x != value;
    if (op == "<")
        return x < value;
    if (op == ">")
        return x > value;
    return op == "<=" ? x <= value : x >= value;
}
unsigned Session::addBreak(int core, const string &target, const string &condition) {
    if (core < 0 || core > 2 || breaks.size() >= 256)
        throw runtime_error("invalid scope or breakpoint limit");
    auto addresses = resolve(target);
    if (addresses.size() > 4096)
        throw runtime_error("too many matching locations");
    breaks.push_back({nextID, core, std::move(addresses), Condition(condition), target});
    return nextID++;
}

namespace {
constexpr std::string_view actors[] = {"cpu0", "cpu1", "dma0",  "dma1",
                                       "dma2", "dma3", "prism", "clover"};
bool accepts(std::string_view actor, Actor a) {
    auto name = actors[int(a)];
    return actor == "all" || actor == name || (actor == "dma" && name.starts_with("dma")) ||
           (actor == "cpu" && name.starts_with("cpu"));
}
void validateActor(const string &actor) {
    if (actor != "all" && actor != "cpu" && actor != "dma" &&
        std::find(std::begin(actors), std::end(actors), actor) == std::end(actors))
        throw runtime_error("unknown actor");
}
string transactionJSON(const Transaction &t) {
    std::ostringstream out;
    out << "{\"id\":" << t.id << ",\"tick\":" << t.tick
        << ",\"actor\":" << quote(actors[int(t.actor)])
        << ",\"op\":" << quote(t.store ? "write" : "read") << ",\"address\":" << t.address
        << ",\"size\":" << t.size << ",\"old\":" << (t.old < 0 ? "null" : to_string(t.old))
        << ",\"value\":" << t.value << "}";
    return out.str();
}
} // namespace
const char *actorName(Actor a) {
    return actors[int(a)].data();
}
unsigned Session::addWatch(string mode, Addr p, Tick size, string actor) {
    if (mode != "read" && mode != "write" && mode != "access")
        throw runtime_error("unknown access mode");
    validateActor(actor);
    if (watches.size() >= 256 || !size || size > 1 << 24 ||
        (region(p, size) < 0 && !(p >= L0_ID && p + size <= L0_ID + 1024) &&
         !(p >= MODEL && p + size <= MODEL + 1536)))
        throw runtime_error("invalid watch range or watch limit");
    watches.push_back({nextID, p, p + Addr(size), mode, actor});
    return nextID++;
}
void Session::traceStart(string actor, Tick size) {
    validateActor(actor);
    if (!size || size > 65536)
        throw runtime_error("expected trace capacity 1..65536");
    capacity = size;
    filter = actor;
    trace.clear();
    lost = 0;
}
void Session::log(string event) {
    if (trace.size() == capacity) {
        trace.pop_front();
        ++lost;
    }
    trace.push_back(std::move(event));
}
void Session::access(Actor actor, Addr p, unsigned n, bool store, int old, Word v) {
    if (!capacity && watches.empty())
        return;
    Transaction t{++serial, m.ticks, actor, p, n, store, old, v};
    if (capacity && accepts(filter, actor))
        log(transactionJSON(t));
    if (!stop.reason.empty() || action == Action::Run || action == Action::Profile)
        return;
    for (auto &w : watches) {
        if (w.start >= p + n || p >= w.end || !accepts(w.actor, actor) ||
            (w.mode != "access" && w.mode != (store ? "write" : "read")))
            continue;
        int core = int(actor) < 2 ? int(actor) : -1;
        stop = {"watchpoint", core, core < 0 ? 0 : m.cpu[core].pc, 0, false, w.id, t};
        return;
    }
}
void Session::retire(int i, const CPU &before, Tick tick) {
    auto &c = m.cpu[i];
    if (c.retired <= before.retired || !accepts(filter, Actor(i)))
        return;
    std::ostringstream out;
    out << "{\"tick\":" << tick << ",\"actor\":" << quote(actors[i])
        << ",\"op\":\"retire\",\"pc\":" << before.pc << ",\"next\":" << c.pc
        << ",\"text\":" << quote(decode(before.pc, before.ir, before.ext)) << ",\"flags\":["
        << before.flags << "," << c.flags << "],\"registers\":[";
    bool comma = false;
    for (int j = 0; j < 16; ++j)
        if (before.r[j] != c.r[j]) {
            out << (comma ? "," : "") << "[" << j << "," << before.r[j] << "," << c.r[j] << "]";
            comma = true;
        }
    log(out.str() + "]}");
}
void Session::trap(int core, int vector, int code) {
    if (capacity && accepts(filter, Actor(core))) {
        std::ostringstream out;
        out << "{\"tick\":" << m.ticks << ",\"actor\":" << quote(actors[core])
            << ",\"op\":\"vector\",\"pc\":" << m.cpu[core].pc << ",\"vector\":" << vector
            << ",\"fault\":" << code << "}";
        log(out.str());
    }
    if (!code)
        return;
    if (action == Action::Cursor || action == Action::Continue || action == Action::Step ||
        action == Action::Next || action == Action::Out || action == Action::TickOnce)
        stop = {"fault", core, m.cpu[core].pc};
}
void Session::inherit(Session &previous) {
    if (!previous.map.program.empty() && !previous.map.mounted(m))
        return;
    map = std::move(previous.map);
    legacy = std::move(previous.legacy);
    breaks = std::move(previous.breaks);
    watches = std::move(previous.watches);
    nextID = previous.nextID;
}
void Session::rewind() {
    stop = {};
    skipped.clear();
    verified = false;
    serial = 0;
    lost = 0;
    trace.clear();
}
const char *Session::completion() const {
    auto &c = m.cpu[selected];
    if (action == Action::Until && c.stage == Fetch && c.pc == destination)
        return "until";
    if (c.retired <= startRetired)
        return nullptr;
    if (action == Action::Step)
        return "step";
    if (c.stage != Fetch)
        return nullptr;
    // The stack grows down. Matching both SP and return PC avoids stopping
    // at the same call site in a deeper recursive or interrupt frame.
    if (action == Action::Next && c.pc == destination && c.pointer(14) == stack)
        return "next";
    unsigned op = c.ir >> 10;
    if (action == Action::Out && (op == RET || op == IRET) && c.pointer(14) > stack)
        return "out";
    return nullptr;
}
bool Session::beforeFetch(int i) {
    auto p = m.cpu[i].pc;
    if (action == Action::Run || action == Action::Profile) {
        skipped.clear();
        return false;
    }
    if (!stop.reason.empty())
        return true;
    if (!verified && !map.program.empty() && p < ROM && !m.unlocked) {
        if (!map.matches(m)) {
            stop = {"stale-map", i, p};
            return true;
        }
        verified = true;
    }
    if (action == Action::Cursor && i == selected && p == destination) {
        stop = {"cursor", i, p};
        return true;
    }
    for (auto &b : breaks) {
        if ((b.core != 2 && b.core != i) ||
            !std::binary_search(b.addresses.begin(), b.addresses.end(), p) ||
            (i == skipCore && p == skipPC && skipped.contains(b.id)) || !b.test.matches(m, i))
            continue;
        stop = {"breakpoint", i, p, 0, false, b.id};
        skipCore = i;
        skipPC = p;
        skipped.insert(b.id);
        return true;
    }
    skipped.clear();
    // A bus grant earlier in this tick may just have retired the selected instruction.
    if (i == selected) {
        if (auto reason = completion()) {
            stop = {reason, i, p};
            return true;
        }
    }
    return false;
}

Stop Session::advance(Action request, Tick limit, int core, Addr target, Word value) {
    if (core < 0 || core > 1)
        throw runtime_error("invalid core");
    auto &c = m.cpu[core];
    auto start = m.ticks;
    Tick initial[] = {m.cpu[0].retired, m.cpu[1].retired};
    selected = core;
    action = request;
    startRetired = c.retired;
    destination = target;
    stack = c.pointer(14);
    if (action == Action::Next) {
        auto word = code(c.pc) ? read(&m.mem[c.pc]) : 0;
        auto op = word >> 10;
        if (c.entering || (op != CALL && op != CALLR) || !instructionWords(word))
            action = Action::Step;
        else
            destination = c.pc + 2 * instructionWords(word);
    }
    if (action == Action::Out && (stack < RAM || stack > TOP - 4 || stack % 2))
        return stop = {"uncertain-stack", core, c.pc};
    if ((action == Action::Until || action == Action::Cursor) && !code(target))
        throw runtime_error("invalid run-to address");
    if (action == Action::Change)
        memory(target, 1);
    if (action == Action::When && target >= 16)
        throw runtime_error("invalid register");
    stop = {};
    // The fixed-duration commands keep their original exact time semantics.
    if ((action == Action::Run || action == Action::Profile) && !capacity) {
        if (limit)
            skipped.clear();
        m.run(limit);
        verified = false;
        return stop = {"run", -1, 0, limit};
    }
    struct Detach {
        Machine &m;
        ~Detach() { m.observer = nullptr; }
    } guard{m};
    m.observer = this;
    if (action == Action::TickOnce)
        limit = 1;
    // A CPU can retire in the arbiter even on its peer's execution slot.
    // Snapshot both pipelines only for an active retirement trace.
    std::array<CPU, 2> before;
    while (stop.reason.empty()) {
        if (auto reason = completion())
            stop = {reason, core, c.pc};
        else if (action == Action::Change && m.mem[target] != value)
            stop = {"watch", core, c.pc};
        else if (action == Action::When && c.r[target] == value)
            stop = {"when", core, c.pc};
        else if (m.ticks - start >= limit) {
            bool blocked =
                (action == Action::Step || action == Action::Next || action == Action::Out) &&
                c.blocked;
            stop = {action == Action::TickOnce ? "tick"
                    : action == Action::Run    ? "run"
                    : blocked                  ? "blocked"
                                               : "limit",
                    core, c.pc};
        } else {
            if (capacity)
                std::copy_n(m.cpu, 2, before.begin());
            auto tick = m.ticks;
            m.run(1);
            if (m.unlocked)
                verified = false;
            if (capacity)
                for (int i = 0; i < 2; ++i)
                    retire(i, before[i], tick);
        }
    }
    stop.elapsed = m.ticks - start;
    stop.retired = stop.core >= 0 && m.cpu[stop.core].retired > initial[stop.core];
    return stop;
}
string Session::list(bool watch) const {
    std::ostringstream out;
    out << "{\"items\":[";
    bool comma = false;
    if (watch)
        for (auto &w : watches) {
            out << (comma ? "," : "") << "{\"id\":" << w.id << ",\"mode\":" << quote(w.mode)
                << ",\"actor\":" << quote(w.actor) << ",\"address\":" << w.start
                << ",\"bytes\":" << w.end - w.start << "}";
            comma = true;
        }
    else
        for (auto &b : breaks) {
            out << (comma ? "," : "") << "{\"id\":" << b.id
                << ",\"core\":" << (b.core == 2 ? "\"both\"" : to_string(b.core))
                << ",\"target\":" << quote(b.target)
                << ",\"condition\":" << quote(b.test.expression) << ",\"addresses\":[";
            for (auto p : b.addresses)
                out << (p == b.addresses.front() ? "" : ",") << p;
            out << "]}";
            comma = true;
        }
    return out.str() + "]}";
}
template <class Range> static string array(const Range &values) {
    std::ostringstream out;
    out << '[';
    bool comma = false;
    for (auto v : values) {
        out << (comma ? "," : "") << +v;
        comma = true;
    }
    return out.str() + "]";
}
static string cpuJSON(Machine &m, int i) {
    auto &c = m.cpu[i];
    Addr sp = c.pointer(14);
    std::vector<Word> stack;
    if (sp >= RAM && sp < TOP && !(sp & 1))
        for (Addr p = sp; p < TOP && stack.size() < 16; p += 2)
            stack.push_back(read(&m.mem[p]));
    std::ostringstream out;
    out << "{\"pc\":" << c.pc << ",\"stage\":" << c.stage << ",\"blocked\":" << c.blocked
        << ",\"wait\":"
        << quote(c.blocked && (c.ir >> 10) < std::size(mnemonics) ? mnemonics[c.ir >> 10] : "")
        << ",\"retired\":" << c.retired << ",\"fault\":" << c.fault << ",\"flags\":" << c.flags
        << ",\"mask\":" << c.mask << ",\"pending\":" << m.pending(i) << ",\"ir\":" << c.ir
        << ",\"extension\":" << c.ext << ",\"entering\":" << c.entering
        << ",\"vector\":" << c.vector << ",\"sp\":" << sp << ",\"stack\":" << array(stack)
        << ",\"regs\":" << array(c.r) << ",\"outgoing\":" << array(m.pipe[i]) << "}";
    return out.str();
}
string Session::devices(const string &name) const {
    std::ostringstream out;
    auto pairAt = [&](Addr p) { return pair(m.reg(p), m.reg(p + 2)); };
    if (name == "cpu0" || name == "cpu1")
        return cpuJSON(m, name.back() - '0');
    if (name == "system") {
        out << "{\"unlocked\":" << m.unlocked << ",\"boot_pc\":" << pairAt(BOOT_PC)
            << ",\"boot_sp\":" << pairAt(BOOT_SP) << ",\"ticks\":" << m.ticks << ",\"timers\":[";
        for (int i = 0; i < 2; ++i)
            out << (i ? "," : "") << "{\"left\":" << m.timers[i].left
                << ",\"reload\":" << m.timers[i].reload << ",\"pending\":" << m.pending(i)
                << ",\"mask\":" << m.cpu[i].mask << "}";
        out << "]}";
    } else if (name == "pipes") {
        out << "{\"out0\":" << array(m.pipe[0]) << ",\"out1\":" << array(m.pipe[1]) << "}";
    } else if (name == "dma") {
        out << "[";
        for (int i = 0; i < 4; ++i) {
            auto &d = m.dma[i];
            out << (i ? "," : "") << "{\"src\":" << d.src << ",\"dst\":" << d.dst
                << ",\"left\":" << d.left << ",\"unread\":" << d.unread
                << ",\"control\":" << d.control << ",\"fifo\":" << array(d.fifo)
                << ",\"status\":" << d.status << ",\"error\":" << d.error
                << ",\"irq\":" << bool(d.control & 128) << "}";
        }
        out << "]";
    } else if (name == "disk") {
        auto &d = m.disk;
        out << "{\"busy\":" << d.busy << ",\"offset\":" << d.offset << ",\"lba\":" << m.reg(LBA)
            << ",\"error\":" << m.reg(DISK_ERR) << ",\"mounted\":" << !d.image.empty()
            << ",\"writable\":" << d.writable << ",\"dirty\":" << d.dirty
            << ",\"generation\":" << m.reg(MEDIA_GEN) << ",\"fifo\":" << d.fifo.size()
            << ",\"status\":" << m.reg(DISK_STATUS) << ",\"writing\":" << d.writing
            << ",\"channel\":" << d.channel << "}";
    } else if (name == "prism") {
        auto &d = m.video;
        out << "{\"mode\":" << d.mode << ",\"front\":" << d.front << ",\"back\":" << pairAt(BACK)
            << ",\"stride\":" << m.reg(STRIDE) << ",\"line\":" << m.reg(LINE)
            << ",\"gpu\":" << m.reg(GPU) << ",\"error\":" << m.reg(VIDEO_ERR)
            << ",\"list\":" << d.list << ",\"fetched\":" << d.fetched << ",\"opcode\":"
            << quote(d.cmd[0] < std::size(prismNames) ? prismNames[d.cmd[0]] : "invalid")
            << ",\"src\":" << d.src << ",\"dst\":" << d.dst << ",\"words_left\":" << d.length
            << ",\"lut_index\":" << m.reg(LUT_INDEX) << ",\"palette_index\":" << m.reg(PAL)
            << ",\"sprite_count\":" << m.reg(SPRITE_COUNT)
            << ",\"tile_count\":" << m.reg(TILE_COUNT) << ",\"command\":" << array(d.cmd)
            << ",\"sprites\":" << pairAt(SPRITES) << ",\"tiles\":" << pairAt(TILES)
            << ",\"palette\":" << array(d.palette) << "}";
    } else if (name == "clover") {
        out << "{\"samples\":" << m.samples << ",\"play\":" << m.reg(PLAY)
            << ",\"error\":" << m.reg(SOUND_ERR) << ",\"score\":" << m.sequence
            << ",\"due\":" << m.due << ",\"tempo\":" << m.reg(SEQ_TEMPO)
            << ",\"control_index\":" << m.reg(X_INDEX);
        if (m.reg(PLAY) && m.sequence <= 131072 - 8) {
            auto p = &m.mem[0x300000 + m.sequence];
            out << ",\"event\":{\"delay\":" << pair(read(p), read(p + 2))
                << ",\"op\":" << unsigned(p[4]) << ",\"voice\":" << unsigned(p[5])
                << ",\"argument\":" << read(p + 6) << "}";
        }
        out << ",\"voices\":[";
        for (int i = 0; i < 4; ++i) {
            auto &v = m.voices[i];
            out << (i ? "," : "") << "{\"position\":" << v.position << ",\"stage\":" << v.stage
                << ",\"level\":" << v.level << ",\"gate\":" << m.reg(V0_GATE + 48 * i)
                << ",\"start\":" << pairAt(V0_START + 48 * i)
                << ",\"end\":" << pairAt(V0_END + 48 * i) << ",\"fx_base\":" << m.effects[i].base
                << ",\"fx_words\":" << m.effects[i].words
                << ",\"parameters\":" << array(std::span(&m.reg(V0_GATE + 48 * i), 24))
                << ",\"controls\":" << array(m.controls[i]) << "}";
        }
        out << "]}";
    } else if (name == "input") {
        std::vector<unsigned> held;
        for (unsigned i = 0; i < std::size(m.down); ++i)
            if (m.down[i])
                held.push_back(i);
        out << "{\"keys\":" << array(m.keys) << ",\"held\":" << array(held)
            << ",\"joy\":" << m.reg(JOY) << ",\"joy2\":" << m.reg(JOY2)
            << ",\"dx\":" << int16_t(m.reg(DX)) << ",\"dy\":" << int16_t(m.reg(DY))
            << ",\"buttons\":" << m.reg(BUTTONS) << "}";
    } else if (name == "link") {
        out << "[";
        for (int i = 0; i < 4; ++i) {
            auto &card = m.cards[i];
            int id = card.id ? card.id : m.samplers[i].installed ? 2 : m.attached[i] ? 1 : 0;
            static constexpr const char *profiles[] = {"empty",  "loopback", "sampler",
                                                       "modem",  "printer",  "scanner",
                                                       "camera", "ethernet", "drive"};
            auto &link = m.linkControl[i];
            out << (i ? "," : "") << "{\"attached\":" << m.attached[i] << ",\"id\":" << id
                << ",\"profile\":" << quote(profiles[id])
                << ",\"revision\":" << (id == 2 ? 2 : !!id) << ",\"irq\":" << link.irq
                << ",\"dma\":" << link.dma << ",\"rx\":" << m.links[i].size()
                << ",\"tx\":" << card.tx.size() << ",\"peak\":" << m.samplers[i].peak
                << ",\"sampler\":" << m.samplers[i].installed
                << ",\"generation\":" << m.drives[i].generation << ",\"error\":" << card.error
                << "}";
        }
        out << "]";
    } else
        throw runtime_error("unknown device");
    return out.str();
}
string Session::state(const string &reason, bool detail) const {
    std::ostringstream out;
    out << "{\"reason\":" << quote(reason) << ",\"ticks\":" << m.ticks
        << ",\"pending_step\":" << m.pendingStep;
    if (detail) {
        out << ",\"core\":" << stop.core << ",\"pc\":" << stop.pc << ",\"elapsed\":" << stop.elapsed
            << ",\"retired\":" << stop.retired << ",\"id\":" << stop.id;
        if (stop.transaction)
            out << ",\"transaction\":" << transactionJSON(*stop.transaction);
    }
    out << ",\"cpu\":[" << cpuJSON(m, 0) << "," << cpuJSON(m, 1) << "],\"dma\":" << devices("dma")
        << ",\"disk\":" << devices("disk") << ",\"video\":" << devices("prism")
        << ",\"audio\":" << devices("clover") << "}";
    return out.str();
}
} // namespace fm::debug
