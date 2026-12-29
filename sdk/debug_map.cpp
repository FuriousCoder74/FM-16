#include "debug.hpp"
#include <charconv>
#include <fstream>
#include <iomanip>

namespace fm::debug {
using std::runtime_error;
Tick number(std::string_view token, int base) {
    if (token.starts_with("0x") || token.starts_with("0X")) {
        token.remove_prefix(2);
        base = 16;
    }
    Tick value{};
    auto end = token.data() + token.size();
    auto result = std::from_chars(token.data(), end, value, base);
    if (result.ec != std::errc{} || result.ptr != end)
        throw runtime_error("invalid number or unknown symbol");
    return value;
}
string hex(Tick value, int digits) {
    std::ostringstream out;
    out << std::hex << std::setfill('0') << std::setw(digits) << value;
    return out.str();
}
string quote(std::string_view s) {
    string out = "\"";
    for (unsigned char c : s) {
        if (c < 32)
            out += "\\u00" + hex(c, 2);
        else {
            if (c == '"' || c == '\\')
                out += '\\';
            out += char(c);
        }
    }
    return out + '"';
}
int region(Tick p, Tick n) {
    for (size_t i = 0; i < std::size(memoryRegions); ++i) {
        auto [a, b] = memoryRegions[i];
        if (n && p >= a && p < b && n <= b - p)
            return int(i);
    }
    return -1;
}
Addr memory(Tick p, Tick n) {
    if (n > 4096 || region(p, n) < 0)
        throw runtime_error("expected 1..4096 bytes in one memory bank");
    return Addr(p);
}
bool code(Addr p) {
    return !(p & 1) && (p < 0x40000 || (p >= ROM && p < ROM + 32768));
}

namespace {
// FuryFS1 boot profile: slot zero, cluster 3. Save extents do not
// participate in the identity of the loaded program.
constexpr Addr root = 68 * 512, start = 72 * 512;
void check(bool ok) {
    if (!ok)
        throw runtime_error("invalid FM-16 debug map");
}
// Read only the packer's v1 schema. No general object recursion, host path
// resolution, evaluation of source, or allocation based on guest offsets.
struct Reader {
    std::ifstream in;
    explicit Reader(const string &path) : in(path, std::ios::binary) {
        check(in && std::filesystem::file_size(path) <= 32 * 1024 * 1024);
    }
    bool take(char c) {
        if ((in >> std::ws).peek() != c)
            return false;
        in.get();
        return true;
    }
    void expect(char c) { check(take(c)); }
    string str() {
        expect('"');
        string s;
        while (in.peek() != '"') {
            int c = in.get();
            check(c >= 32 && s.size() < 65536);
            if (c == '\\') {
                c = in.get();
                string escapes = "\"\\/bfnrt";
                if (c == 'u') {
                    char h[4];
                    check(bool(in.read(h, 4)));
                    c = int(number(std::string_view(h, 4), 16));
                    check(c < 32);
                } else {
                    auto pos = escapes.find(char(c));
                    check(pos != string::npos);
                    c = "\"\\/\b\f\n\r\t"[pos];
                }
            }
            s += char(c);
        }
        in.get();
        return s;
    }
    void key(const char *name) {
        check(str() == name);
        expect(':');
    }
    string field(const char *name) {
        expect(',');
        key(name);
        return str();
    }
    Addr integer(const char *name) {
        key(name);
        Addr n{};
        check((in >> std::ws).peek() >= '0' && in.peek() <= '9' && bool(in >> n));
        return n;
    }
    Addr num(const char *name) {
        expect(',');
        return integer(name);
    }
    template <class F> void rows(const char *name, F f) {
        expect(',');
        key(name);
        expect('[');
        if (take(']'))
            return;
        unsigned count = 0;
        do {
            check(++count <= 131072);
            expect('{');
            f();
            expect('}');
        } while (take(','));
        expect(']');
    }
};
string identity(std::span<const Byte> bytes) {
    Tick h = 14695981039346656037ull;
    for (Byte b : bytes)
        h = (h ^ b) * 1099511628211ull;
    return hex(h, 16);
}
Addr load32(const Byte *p) {
    return pair(read(p), read(p + 2));
}
} // namespace
bool SourceMap::mounted(const Machine &m) const {
    auto &disk = m.disk.image;
    if (disk.size() != 33554432 ||
        std::string_view(reinterpret_cast<const char *>(&disk[root]), 8) != "BOOT.EXE" ||
        read(&disk[root + 14]) != 3)
        return false;
    auto size = load32(&disk[root + 16]);
    auto version = read(&disk[start + 4]);
    auto limit = version == 1 ? 127u : version == 2 ? 3073u : 0u;
    if (size < 1024 || size > limit * 512 || size % 512 || load32(&disk[start + 24]) != size)
        return false;
    // SDK maps describe contiguous boot bytes. Reject a redirected FAT chain
    // even when the original sectors are still present on the medium.
    auto last = 2 + (size + 2047) / 2048;
    for (Addr cluster = 3; cluster <= last; ++cluster)
        if (read(&disk[512 + 2 * cluster]) != (cluster == last ? 0xffffu : cluster + 1))
            return false;
    return identity(std::span(disk).subspan(start, size)) == boot;
}
void SourceMap::load(const Machine &m, const string &path) {
    Reader r(path);
    r.expect('{');
    r.key("schema");
    check(r.str() == "fm16-debug-map-v1");
    if (r.field("contract") != contractDigest)
        throw runtime_error("stale contract");
    boot = r.field("boot_id");
    string rom = r.field("rom_id");
    if (!rom.empty() && rom != identity(std::span(m.mem).subspan(ROM, 32768)))
        throw runtime_error("stale ROM");
    if (!mounted(m))
        throw runtime_error("stale BOOT.EXE");
    auto &disk = m.disk.image;
    auto size = load32(&disk[root + 16]);
    auto exe = &disk[start];
    check(r.num("entry_pc") == load32(exe + 8));
    std::vector<string> paths;
    size_t pathBytes = 0;
    r.rows("sources", [&] {
        check(r.integer("id") == paths.size());
        paths.push_back(r.field("path"));
        check(!paths.back().empty() && r.field("sha256").size() == 64);
    });
    std::map<int, Addr> ends, cursors;
    unsigned i = 0;
    r.rows("segments", [&] {
        check(i < read(exe + 16) && i < 5);
        auto seg = exe + 32 + 24 * i++;
        int bank = seg[0];
        check(bank < 5 && !ends.contains(bank));
        r.key("region");
        check(r.str() == regionNames[bank]);
        auto base = r.num("address"), offset = r.num("file_offset"), n = r.num("bytes");
        check(base == memoryRegions[bank][0] && region(base, n) == bank && offset <= size &&
              n <= size - offset);
        check(offset == load32(seg + 8) && n == load32(seg + 12) &&
              r.num("capacity") == memoryRegions[bank][1] - base);
        if (!bank)
            program.assign(exe + offset, exe + offset + n);
        ends[bank] = base + n;
        cursors[bank] = base;
    });
    check(i == read(exe + 16) && !program.empty());
    auto location = [&](bool symbol, Addr bytes) {
        Location loc;
        loc.bytes = bytes;
        loc.kind = r.field("kind");
        string section = r.field("region");
        loc.address = r.num("address");
        if (loc.kind == "constant")
            check(symbol);
        else {
            int bank = region(loc.address);
            check(bank >= 0 && section == regionNames[bank] && ends.contains(bank));
            check(loc.kind == "data" || (loc.kind == "code" && bank == 0 && code(loc.address)));
            check(loc.address <= ends.at(bank) && bytes <= ends.at(bank) - loc.address);
            if (!symbol) {
                check(bytes && loc.address == cursors[bank]);
                cursors[bank] += bytes;
            }
        }
        auto source = r.num("source");
        check(source < paths.size());
        pathBytes += paths[source].size();
        check(pathBytes <= 32 * 1024 * 1024);
        loc.path = paths[source];
        loc.line = r.num("line");
        loc.column = r.num("column");
        loc.text = r.field("text");
        check(loc.line && loc.column && loc.column <= loc.text.size() + 1);
        return loc;
    };
    r.rows("symbols", [&] {
        r.key("name");
        auto name = r.str();
        auto loc = location(true, 0);
        check(symbols.emplace(name, loc).second);
        if (loc.kind != "constant")
            labels.emplace(loc.address, name);
    });
    r.rows("lines", [&] {
        auto loc = location(false, r.integer("bytes"));
        if (loc.kind == "code") {
            check(loc.bytes >= 2 &&
                  loc.bytes == 2u * instructionWords(read(&program[loc.address])));
        }
        check(lines.emplace(loc.address, loc).second);
    });
    r.expect('}');
    check((r.in >> std::ws).peek() == EOF);
    for (auto &[name, loc] : symbols)
        if (loc.kind == "code")
            check(lines.contains(loc.address) && lines.at(loc.address).kind == "code");
    if (m.fetchedProgram && !m.unlocked && !matches(m))
        throw runtime_error("stale loaded PRAM");
}
bool SourceMap::matches(const Machine &m) const {
    return std::equal(program.begin(), program.end(), m.mem.begin());
}
void Session::loadMap(const string &path) {
    SourceMap fresh;
    fresh.load(m, path);
    map = std::move(fresh);
    legacy.clear();
    breaks.clear();
    watches.clear();
    rewind();
}
Addr Session::address(const string &token) const {
    Tick n = map.symbols.contains(token) ? map.symbols.at(token).address
             : legacy.contains(token)    ? legacy.at(token)
                                         : number(token);
    if (n >= 1 << 24)
        throw runtime_error("expected a 24-bit byte address");
    return Addr(n);
}
std::vector<Addr> Session::resolve(const string &token) const {
    if (auto pos = token.rfind(':'); pos != string::npos) {
        auto path = token.substr(0, pos);
        Tick line = number(token.substr(pos + 1));
        std::vector<Addr> result;
        for (auto &[pc, loc] : map.lines)
            if (loc.kind == "code" && loc.path == path && loc.line == line)
                result.push_back(pc);
        if (result.empty())
            throw runtime_error("no instruction on this source line");
        return result;
    }
    auto p = address(token);
    if (!code(p))
        throw runtime_error("expected an aligned PRAM or ROM address");
    if (map.symbols.contains(token) && map.symbols.at(token).kind != "code")
        throw runtime_error("not a code label");
    if (!map.program.empty() && p < ROM &&
        (!map.lines.contains(p) || map.lines.at(p).kind != "code"))
        throw runtime_error("not an instruction boundary");
    return {p};
}
} // namespace fm::debug
