#include "machine.hpp"

namespace fm {
constexpr Tick hz = 24000000;

void Machine::installCard(int k, Word id) {
    if (unsigned(k) >= 4 || id < Modem || id > FuryDrive)
        return;
    attach(k, true);
    inputEvent("card", k, id);
    auto &c = cards[k];
    c.id = id;
    c.width = id == Camera ? 160 : 640;
    c.height = id == Camera ? 100 : 800;
}

void Machine::scheduleCard(int k, Tick delay) {
    cards[k].next = ticks + delay;
    nextCard = std::min(nextCard, ticks + delay);
}

void Machine::cardError(int k, Word why) {
    auto &c = cards[k];
    c.error = why;
    c.active = false;
    c.next = 0;
    cancelLink(k);
    linkEvent(k, 4);
}

void Machine::lineState(int k, bool offline) {
    if (unsigned(k) >= 4 || !cards[k].id || cards[k].id==FuryDrive)
        return;
    inputEvent("line", k, offline);
    auto &c = cards[k];
    c.offline = offline;
    if (offline && c.id != Printer) {
        c.carrier = c.online = false;
        c.command.clear();
        c.plus = 0;
        c.answer = 0;
        c.tx.clear();
        c.reply.clear();
        links[k].clear();
        cardError(k, 2);
        if (c.id == Modem) {
            for (char ch : std::string("NO CARRIER\r\n"))
                c.reply.push_back(ch);
            scheduleCard(k, 1);
        }
    }
    if (!offline && c.error == 2)
        c.error = 0;
    linkEvent(k, 8);
}

// Called on the simulation thread when the user explicitly selects a
// live source. Do not present test bars while the session starts.
void Machine::awaitCamera(int k) {
    if (unsigned(k) >= 4 || cards[k].id != Camera)
        return;
    auto &c = cards[k];
    c.live = true;
    c.fresh = false;
    c.stale = 0;
    c.pixels.clear();
}

// Host frames are bounded RGB565 surfaces. The device samples them only at
// its own deadlines. An empty surface restores the built-in test pattern.
void Machine::feedPixels(int k, std::vector<Byte> data) {
    if (unsigned(k) >= 4)
        return;
    auto &c = cards[k];
    if ((c.id != Camera && c.id != Scanner) || (c.id == Scanner && c.active))
        return;
    if (!data.empty() && data.size() != (c.id == Camera ? 32000 : 1024000))
        return;
    if (record) {
        *record << ticks << " pixels " << k << ' ' << data.size() << ' ';
        for (Byte b : data)
            *record << "0123456789abcdef"[b >> 4] << "0123456789abcdef"[b & 15];
        *record << '\n';
    }
    c.live = !data.empty();
    c.fresh = true;
    c.pixels = std::move(data);
}

bool Machine::cardRegister(int k, unsigned off, bool store, Word &v) {
    auto &c = cards[k];
    auto &ctl = linkControl[k];
    auto &rx = links[k];
    if (off == 14 || off == 16)
        return endpoint(L0_ID + 256 * k + off, store, v, true, false);
    if (c.id == FuryDrive && (store || off >= 32))
        return driveRegister(k, off, store, v);
    if (store) {
        if (off == 12 && !v)
            return true;
        if (off == 12 && v == 1) {
            cancelLink(k);
            rx.clear();
            ctl.control = ctl.irq = 0;
            Card reset;
            reset.id = c.id;
            reset.offline = c.offline;
            reset.live = c.live;
            reset.pixels = std::move(c.pixels);
            reset.printed = std::move(c.printed);
            reset.raster = c.raster;
            reset.width = c.id == Camera ? 160 : 640;
            reset.height = c.id == Camera ? 100 : 800;
            c = std::move(reset);
            return true;
        }
        if (c.active || (!rx.empty() && c.id != Modem)) {
            if (off == 12 && v == 3 && c.id == Printer && c.active && c.tx.empty()) {
                if ((ctl.control && c.job.size() != 64000) || c.job.empty())
                    cardError(k, 1);
                else {
                    c.printed = std::move(c.job);
                    c.raster = ctl.control;
                    c.active = false;
                    c.done = true;
                    linkEvent(k, 2);
                }
            } else if (off == 12 && v == 4 && c.id == Ethernet)
                rx.clear();
            else {
                c.error = 3;
                linkEvent(k, 4);
            }
            return true;
        }
        if (off == 10 && v <= 1)
            ctl.control = v;
        else if (off == 34 && c.id == Ethernet)
            c.length = v;
        else if (off == 52 && c.id == Modem && v >= 300 && v <= 57600)
            c.baud = v;
        else if (off == 54 && c.id == Modem && v < 8 && (v & 3) != 3)
            c.framing = v;
        else if (c.id == Scanner && off >= 40 && off <= 46) {
            if (off == 40)
                c.width = v;
            if (off == 42)
                c.height = v;
            if (off == 44)
                c.x = v;
            if (off == 46)
                c.y = v;
        } else if (off == 12 && v == 2 && c.id != Modem) {
            c.done = false;
            c.error = c.row = c.seq = c.drops = c.stale = 0;
            if (c.offline && c.id != Printer)
                cardError(k, 2);
            else if (c.id == Scanner &&
                     (!c.width || !c.height || c.x + c.width > 640 || c.y + c.height > 800))
                cardError(k, 1);
            else if (c.id == Ethernet &&
                     (c.length < 14 || c.length > 2048 || c.tx.size() != (c.length + 1u) / 2))
                cardError(k, 1);
            else {
                c.active = true;
                if (c.id == Printer)
                    c.job.clear();
                if (c.id == Scanner)
                    scheduleCard(k, 48000);
                if (c.id == Camera)
                    scheduleCard(k, hz / 10);
                if (c.id == Ethernet)
                    scheduleCard(k, ((std::max<int>(60, c.length) + 24) * 96 + 4) / 5);
            }
        } else if (off != 12 || v) {
            c.error = 1;
            linkEvent(k, 4);
        }
        return true;
    }
    switch (off) {
    case 0:
        v = c.id;
        break;
    case 2:
        v = 0x4616;
        break;
    case 4:
        v = 1;
        break;
    case 6:
        v = 3;
        break;
    case 8:
        v = rx.size();
        break;
    case 10:
        v = ctl.control;
        break;
    case 18:
        v = c.capacity();
        break;
    case 34:
        v = c.length;
        break;
    case 36:
        v = (!rx.empty()) |
            (c.id != Camera && c.id != Scanner && (c.id != Printer || c.active) &&
                     c.tx.size() < c.capacity() && !(c.id == Ethernet && c.active)
                 ? 2
                 : 0) |
            (c.active ? 4 : 0) | (c.offline ? 8 : 0) | (c.carrier ? 16 : 0) | (c.done ? 32 : 0) |
            (!c.tx.empty() ? 64 : 0) | (c.error ? 128 : 0);
        break;
    case 38:
        v = c.error;
        break;
    case 40:
        v = c.width;
        break;
    case 42:
        v = c.height;
        break;
    case 44:
        v = c.x;
        break;
    case 46:
        v = c.y;
        break;
    case 48:
        v = c.seq;
        break;
    case 50:
        v = c.drops;
        break;
    case 52:
        v = c.baud;
        break;
    case 54:
        v = c.framing;
        break;
    case 56:
        v = 0x4602;
        break;
    case 58:
        v = 0x164d;
        break;
    case 60:
        v = (k + 1) << 8;
        break;
    case 62:
        v = c.row;
        break;
    default:
        v = 0;
    }
    return true;
}

void Machine::serialTick(int k) {
    auto &c = cards[k];
    auto reply = [&](const std::string &s) {
        for (Byte b : s) {
            if (c.reply.size() >= 512) {
                c.error = 4;
                linkEvent(k, 4);
                break;
            }
            c.reply.push_back(b);
        }
    };
    if (c.answer && ticks >= c.answer) {
        c.answer = 0;
        c.carrier = c.online = c.dial <= 2;
        if (c.carrier)
            reply(c.dial == 1 ? "CONNECT\r\nFM-16 BBS\r\nHELP FOR MENU\r\n> " : "CONNECT\r\n");
        else
            reply(c.dial == 3 ? "BUSY\r\n" : "NO ANSWER\r\n");
    }
    if (c.plus && ticks - c.last >= hz) {
        if (c.plus == 3) {
            c.online = false;
            reply("OK\r\n");
        } else
            reply(std::string(c.plus, '+'));
        c.plus = 0;
    }
    if (!c.tx.empty()) {
        Byte b = c.tx.front();
        c.tx.pop_front();
        linkEvent(k, 2);
        if (c.offline)
            reply("NO CARRIER\r\n");
        else if (linkControl[k].control)
            reply(std::string(1, b));
        else if (c.answer) {
            c.answer = 0;
            reply("NO CARRIER\r\n");
        } else if (c.online && b == '+' && (c.plus || ticks - c.last >= hz) && c.plus < 3)
            ++c.plus;
        else if (c.online && c.dial == 2) {
            reply(std::string(c.plus, '+') + char(b));
            c.plus = 0;
        } else {
            c.plus = 0;
            if (c.echo || c.online)
                reply(std::string(1, b));
            if (b == 8 && !c.command.empty())
                c.command.pop_back();
            if (b >= 32 && b < 127 && c.command.size() < 80)
                c.command += char(b >= 'a' && b <= 'z' ? b - 32 : b);
            if (b == 13) {
                auto s = std::move(c.command);
                c.command.clear();
                reply("\n");
                if (c.online) {
                    if (s == "BYE") {
                        c.online = c.carrier = false;
                        reply("NO CARRIER\r\n");
                    } else if (s == "NEWS")
                        reply("WELCOME TO FURYLINK. ENJOY YOUR STAY.\r\n> ");
                    else
                        reply("HELP  NEWS  BYE\r\n> ");
                } else if (s.starts_with("ATDT") && s.size() > 4) {
                    c.dial = s == "ATDT1" ? 1 : s == "ATDT2" ? 2 : s == "ATDT3" ? 3 : 4;
                    c.answer = ticks + (c.dial == 4 ? hz * 3 : hz / 2);
                } else if (s == "AT" || s == "ATZ" || s == "ATH" || s == "ATE0" || s == "ATE1") {
                    if (s == "ATZ" || s == "ATH")
                        c.carrier = false;
                    if (s == "ATZ" || s == "ATE1")
                        c.echo = true;
                    if (s == "ATE0")
                        c.echo = false;
                    reply("OK\r\n");
                } else
                    reply("ERROR\r\n");
            }
        }
        c.last = ticks;
    }
    if (!c.reply.empty()) {
        if (links[k].size() < c.capacity()) {
            links[k].push_back(c.reply.front());
            linkEvent(k, 1);
        } else {
            c.error = 4;
            linkEvent(k, 4);
        }
        c.reply.pop_front();
    }
    if (!c.tx.empty() || !c.reply.empty() || c.answer || c.plus)
        scheduleCard(k, hz * (10 + !!(c.framing & 3) + !!(c.framing & 4)) / c.baud);
}

void Machine::imageTick(int k) {
    auto &c = cards[k];
    auto &rx = links[k];
    bool cam = c.id == Camera, color = linkControl[k].control;
    scheduleCard(k, cam ? hz / 10 : 48000);
    if (!rx.empty()) {
        if (cam)
            ++c.drops;
        return;
    }
    if (cam && c.live && !c.fresh) {
        ++c.drops;
        if (++c.stale >= (c.pixels.empty() ? 50 : 10))
            cardError(k, 5);
        return;
    }
    c.fresh = false;
    c.stale = 0;
    if (!cam && c.row >= c.height) {
        c.next = 0;
        return;
    }
    unsigned count = c.width * (cam ? c.height : 1);
    c.length = count * (color ? 2 : 1);
    Word bars[] = {0xffff, 0xffe0, 0x07ff, 0x07e0, 0xf81f, 0xf800, 0x001f, 0};
    for (unsigned i = 0; i < count; ++i) {
        unsigned x = c.x + i % c.width, y = c.y + (cam ? i / c.width : c.row);
        Word p = bars[x / (cam ? 20 : 80)];
        if (c.live)
            p = read(c.pixels.data() + 2 * (y * (cam ? 160 : 640) + x));
        else if (cam && y >= 90)
            p = x / 8 == c.seq % 20 ? 0xffff : 0;
        else if (!cam && y % 100 < 2)
            p = 0;
        if (color)
            rx.push_back(p);
        else {
            Byte gray = ((p >> 11) * 77 / 31 + ((p >> 5) & 63) * 150 / 63 + (p & 31) * 28 / 31);
            if (i & 1)
                rx.back() |= gray << 8;
            else
                rx.push_back(gray);
        }
    }
    if (!cam)
        ++c.row;
    ++c.seq;
    linkEvent(k, 1);
}

void Machine::sendFrame(int k) {
    auto &c = cards[k];
    auto data = c.tx;
    if (c.length & 1)
        data.back() &= 255;
    bool broadcast = data[0] == 65535 && data[1] == 65535 && data[2] == 65535;
    // Local switch with an echo station at 02:46:4d:16:00:fe.
    for (int j = 0; j < 4; ++j) {
        auto &peer = cards[j];
        if (peer.id != Ethernet || peer.offline)
            continue;
        bool echo = j == k;
        if (!(broadcast && !echo) &&
            !(data[0] == 0x4602 && data[1] == 0x164d && data[2] == (echo ? 0xfe00 : (j + 1) << 8)))
            continue;
        if (!links[j].empty() || (peer.active && !echo)) {
            ++peer.drops;
            peer.error = 4;
            linkEvent(j, 4);
            continue;
        }
        links[j] = data;
        peer.length = c.length;
        if (echo)
            for (int i = 0; i < 3; ++i)
                std::swap(links[j][i], links[j][i + 3]);
        linkEvent(j, 1);
    }
    c.tx.clear();
    c.active = false;
    c.done = true;
    linkEvent(k, 2);
}

void Machine::cardTick() {
    nextCard = ~Tick{};
    for (int k = 0; k < 4; ++k) {
        auto &c = cards[k];
        if (!c.next)
            continue;
        if (c.next <= ticks) {
            c.next = 0;
            if (c.id == FuryDrive)
                driveTick(k);
            if (c.id == Modem)
                serialTick(k);
            if (c.id == Scanner || c.id == Camera)
                imageTick(k);
            if (c.id == Ethernet)
                sendFrame(k);
            if (c.id == Printer && !c.tx.empty()) {
                if (!c.offline) {
                    if (c.job.size() >= 64000) {
                        cardError(k, 4);
                        continue;
                    }
                    auto w = c.tx.front();
                    c.tx.pop_front();
                    c.job.push_back(Byte(w));
                    if (linkControl[k].control)
                        c.job.push_back(Byte(w >> 8));
                    linkEvent(k, 2);
                }
                if (!c.tx.empty())
                    scheduleCard(k, 2400);
            }
        }
        if (c.next)
            nextCard = std::min(nextCard, c.next);
    }
}
} // namespace fm
