#include "machine.hpp"
namespace fm {
int instructionWords(Word w) {
    unsigned op = w >> 10, a = w >> 6 & 15, b = w >> 2 & 15, m = w & 3;
    if (op >= std::size(formats))
        return 0;
    switch (formats[op]) {
    case Format::none:
        return !(w & 1023);
    case Format::reg:
        return !b && !m;
    case Format::rr:
        return !m;
    case Format::math:
        return m < 2;
    case Format::imm:
        return (!b && !m) * 2;
    case Format::mem:
        return !(b & 1) && m < 2 ? 1 + m : 0;
    case Format::ptr:
        return !a && !(b & 1) && !m;
    case Format::cas:
        return (!(b & 1) && !m) * 2;
    case Format::signal:
        return (!a && b < 2 && !m) * 2;
    default:
        return (!(w & 1023)) * 2;
    }
}
void Machine::trap(int i, int vector, int code) {
    auto &c = cpu[i];
    if (code)
        c.fault = code;
    if (observer) observer->trap(i, vector, code);
    if (trace)
        log("vector", i, c.pc, vector);
    c.vector = ROM + 256 + 4 * vector;
    c.stage = VectorLo;
    c.entering = true;
    c.blocked = false;
    c.saved[0] = c.next >> 16;
    c.saved[1] = c.next;
    c.saved[2] = c.flags;
}
void Machine::push(int i, int count) {
    auto &c = cpu[i];
    auto sp = c.pointer(14);
    if (sp > TOP || sp < RAM + count * 2 || sp % 2) {
        if (c.entering) {
            c.fault = 4;
            if (observer) observer->trap(i,14,4);
            c.stage = Stopped;
        } else {
            c.next = c.pc;
            trap(i, 14, 4);
        }
        return;
    }
    c.sp = sp - count * 2;
    c.addr = sp - 2;
    c.count = count;
    c.index = 0;
    c.stage = Bus;
}
void Machine::execute(int i) {
    auto &c = cpu[i];
    auto &r = c.r;
    auto fault = [&](int code) {
        c.next = c.pc;
        trap(i, 14, code);
    };
    if (c.stage == Stopped || c.stage == Bus)
        return;
    if (c.stage == VectorLo) {
        c.target = read(&mem[c.vector]);
        c.stage = VectorHi;
        return;
    }
    if (c.stage == VectorHi) {
        c.target |= Addr(read(&mem[c.vector + 2])) << 16;
        if (!executable(c.target)) {
            c.stage = Stopped;
            if (!c.fault)
                c.fault = 2;
            if (observer) observer->trap(i,14,c.fault);
            return;
        }
        push(i, 3);
        return;
    }
    if (c.stage == Fetch || c.blocked) {
        // pending() has no side effects, so skip it while interrupts are off.
        Word irq = c.flags & IE ? pending(i) & c.mask : 0;
        for (int k = 0; irq && k < 4; k++)
            if (!(dma[k].control & 128))
                irq &= ~(8 << k);
        if (irq) {
            c.next = c.pc;
            trap(i, std::countr_zero(irq));
            return;
        }
    }
    if (c.stage == Fetch || c.stage == Extension) {
        bool first = c.stage == Fetch;
        if (first && observer && observer->beforeFetch(i)) {
            pendingStep = true;
            return;
        }
        if (first)
            c.next = c.pc;
        if (!executable(c.next))
            return fault(2);
        auto w = read(&mem[c.next]);
        c.next += 2;
        if (first) {
            if (!i && c.pc < 0x40000) fetchedProgram=true;
            if (trace)
                log("fetch", i, c.pc, w);
            c.ir = w;
            c.ext = 0;
            int n = instructionWords(w);
            if (!n)
                return fault(1);
            if (n == 2) {
                c.stage = Extension;
                return;
            }
        } else
            c.ext = w;
        unsigned op = c.ir >> 10;
        c.delay = op == LPM || op == LPMB ? 2 : op == MUL ? 4 : (op == DIV || op == MOD) ? 16 : 1;
        c.stage = Execute;
        return;
    }
    if (c.delay && --c.delay)
        return;
    unsigned op = c.ir >> 10, a = c.ir >> 6 & 15, b = c.ir >> 2 & 15, m = c.ir & 3;
    Word x = r[a], y = r[b], e = c.ext, f = c.flags;
    int sx = int16_t(x), sy = int16_t(y), s = y & 15;
    auto result = [&](Addr z, bool carry = false, bool overflow = false) {
        Word w = z;
        c.flags =
            (f & IE) | (!w ? Z : 0) | (w & 32768 ? N : 0) | (carry ? C : 0) | (overflow ? V : 0);
        if (op != CMP && op != TEST)
            r[a] = w;
    };
    auto add = [&](Word l, Word h, bool sub) {
        int z = sub ? l - h : l + h;
        int t = sub ? int16_t(l) - int16_t(h) : int16_t(l) + int16_t(h);
        result(z, sub ? z >= 0 : z > 65535, t < -32768 || t > 32767);
    };
    // Evaluate a branch condition only when a jump executes.
    auto take = [f](unsigned cond) {
        bool lt = bool(f & N) != bool(f & V);
        switch (cond) {
        case 0: return true;
        case 1: return bool(f & Z);
        case 2: return !(f & Z);
        case 3: return bool(f & C);
        case 4: return !(f & C);
        case 5: return lt;
        case 6: return !lt && !(f & Z);
        case 7: return lt || bool(f & Z);
        default: return !lt;
        }
    };
    switch (op) {
    case NOP:
        break;
    case MOV:
        r[a] = y;
        break;
    case LDI:
        r[a] = e;
        break;
    case ADD:
        add(x, y, false);
        break;
    case SUB:
    case CMP:
        add(x, y, true);
        break;
    case INC:
        add(x, 1, false);
        break;
    case DEC:
        add(x, 1, true);
        break;
    case NEG:
        add(0, x, true);
        break;
    case MUL:
        if (m)
            result(sx * sy, false, sx * sy < -32768 || sx * sy > 32767);
        else
            result(Addr(x) * y, Addr(x) * y > 65535);
        break;
    case DIV:
    case MOD:
        if (!y)
            return fault(3);
        if (op == DIV)
            result(m ? sx / sy : x / y, false, m && sx == -32768 && sy == -1);
        else
            result(m ? sx % sy : x % y);
        break;
    case AND:
    case TEST:
        result(x & y);
        break;
    case OR:
        result(x | y);
        break;
    case XOR:
        result(x ^ y);
        break;
    case NOT:
        result(~x);
        break;
    case SHL:
        if (s)
            result(Addr(x) << s, (x >> (16 - s)) & 1);
        break;
    case SAR:
    case SHR:
        if (s)
            result((op == SAR ? sx : int(x)) >> s, (x >> (s - 1)) & 1);
        break;
    case LD:
    case ST:
    case LDB:
    case STB:
    case LPM:
    case LPMB:
    case CAS:
    case XCHG: {
        if (op == CAS && e > 15)
            return fault(1);
        Addr p = c.pointer(b);
        if (p >= 1 << 24)
            return fault(2);
        p += m ? int16_t(e) : 0;
        bool byte = op == LDB || op == STB || op == LPMB;
        if (!byte && p % 2)
            return fault(2);
        if (op == LPM || op == LPMB) {
            if (!(p < 0x40000 || (p >= ROM && p < ROM + 32768)))
                return fault(2);
            r[a] = byte ? mem[p] : read(&mem[p]);
            observe(Actor(i), p, byte ? 1 : 2, false, r[a], r[a]);
            break;
        }
        if (!(p >= RAM && p < TOP) &&
            !(!byte && op != CAS && op != XCHG &&
              ((p >= MODEL && p < MODEL + 1536) || (p >= L0_ID && p < L0_ID + 1024))))
            return fault(2);
        c.addr = p;
        c.count = 0;
        c.stage = Bus;
        return;
    }
    case JMP:
    case JZ:
    case JNZ:
    case JC:
    case JNC:
    case JL:
    case JG:
    case JLE:
    case JGE:
        if (!take(op - JMP))
            break;
        [[fallthrough]];
    case CALL:
    case JMPR:
    case CALLR:
        c.target = (op == JMPR || op == CALLR) ? c.pointer(b) : c.next + 2 * int16_t(e);
        if (!executable(c.target))
            return fault(2);
        if (op == CALL || op == CALLR) {
            c.saved[0] = c.next >> 16;
            c.saved[1] = c.next;
            return push(i, 2);
        }
        c.next = c.target;
        break;
    case PUSH:
        c.saved[0] = x;
        return push(i, 1);
    case POP:
    case IRET:
    case RET:
        c.count = op == POP ? 1 : op == RET ? 2 : 3;
        c.addr = c.pointer(14);
        if (c.addr < RAM || c.addr > TOP - 2 * c.count || c.addr % 2)
            return fault(4);
        c.sp = c.addr + c.count * 2;
        c.index = 0;
        c.stage = Bus;
        return;
    case INT:
        if (e > 239)
            return fault(1);
        return trap(i, 16 + e);
    case EI:
        c.flags |= IE;
        break;
    case DI:
        c.flags &= ~IE;
        break;
    case HALT:
        c.finish();
        c.stage = Stopped;
        return;
    case COREID:
        r[a] = i;
        break;
    case SIGNAL:
        cpu[b].edges |= e;
        break;
    case WAIT:
        if (!(pending(i) & e)) {
            c.blocked = true;
            return;
        }
        break;
    case PIPESTAT:
        r[a] = pipe[1 - i].size() | (pipe[i].size() << 8);
        break;
    case SEND:
    case RECV:
    case TRYSEND:
    case TRYRECV: {
        bool send = op == SEND || op == TRYSEND;
        auto &q = pipe[send ? i : 1 - i];
        bool ok = send ? q.size() < 32 : !q.empty();
        if (op >= TRYSEND)
            c.flags = (f & ~C) | (ok ? C : 0);
        else if (!ok) {
            c.blocked = true;
            return;
        }
        if (ok) {
            if (send)
                q.push_back(x);
            else {
                r[a] = q.front();
                q.pop_front();
            }
        }
        break;
    }
    default:
        return fault(1);
    }
    c.finish();
}
void Machine::grant(int i) {
    auto &c = cpu[i];
    auto p = c.addr;
    if (trace)
        log("grant", i, p, c.ir);
    unsigned op = c.ir >> 10, a = c.ir >> 6 & 15;
    auto fault = [&](int n) {
        c.next = c.pc;
        trap(i, 14, n);
    };
    if (c.count) {
        bool store = c.entering || op == CALL || op == CALLR || op == PUSH;
        Word old = read(&mem[p]);
        if (store)
            write(&mem[p], c.saved[c.index]);
        else
            c.saved[c.index] = old;
        observe(Actor(i), p, 2, store, old, c.saved[c.index]);
        c.addr += store ? -2 : 2;
        if (++c.index < c.count)
            return;
        if (!store && op != POP) {
            auto dest = pair(c.saved[c.count - 2], c.saved[c.count - 1]);
            if (!executable(dest) || (op == IRET && c.saved[0] > 31))
                return fault(4);
            c.next = dest;
            if (op == IRET)
                c.flags = c.saved[0];
        }
        c.stack(c.sp);
        if (c.entering) {
            c.entering = false;
            c.flags &= ~IE;
            c.pc = c.target;
            c.stage = Fetch;
            if (c.vector >= ROM + 0x140)
                c.retired++;
            return;
        }
        if (op == POP)
            c.r[a] = c.saved[0];
        if (op == CALL || op == CALLR)
            c.next = c.target;
    } else if (p >= L0_ID) {
        Word value = c.r[a];
        if (!access(i, p, op == ST, value))
            return fault(2);
        observe(Actor(i), p, 2, op == ST, -1, value);
        if (op == LD)
            c.r[a] = value;
    } else {
        bool byte = op == STB || op == LDB;
        Word old = byte ? mem[p] : read(&mem[p]);
        auto &dest = c.r[a];
        if (op == ST)
            write(&mem[p], dest);
        else if (op == STB)
            mem[p] = dest;
        else if (op == CAS || op == XCHG) {
            bool equal = dest == old;
            if (!c.exclusive) observe(Actor(i), p, 2, false, old, old);
            if ((equal || op == XCHG) && !c.exclusive) {
                owner = i;
                c.exclusive = true;
                return;
            }
            if (equal || op == XCHG) {
                write(&mem[p], op == CAS ? c.r[c.ext] : dest);
                observe(Actor(i), p, 2, true, old, read(&mem[p]));
            }
            if (op == CAS)
                c.flags = (c.flags & ~Z) | (equal ? Z : 0);
            owner = -1;
            c.exclusive = false;
            dest = old;
        } else
            dest = old;
        if (op != CAS && op != XCHG)
            observe(Actor(i), p, byte ? 1 : 2, op == ST || op == STB, old,
                    byte ? Byte(dest) : dest);
    }
    c.finish();
}
} // namespace fm
