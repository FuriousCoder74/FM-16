#pragma once
#include "machine.hpp"
#include <map>
#include <optional>
#include <set>
#include <sstream>

namespace fm::debug {
using std::string;
Tick number(std::string_view, int base = 10);
string hex(Tick value, int digits = 0);
const char *actorName(Actor);
string quote(std::string_view);
int region(Tick address, Tick bytes = 1);
Addr memory(Tick address, Tick bytes);
bool code(Addr);
struct Location {
    Addr address{}, bytes{};
    string kind, path, text;
    unsigned line{}, column{};
};
struct SourceMap {
    std::map<Addr, Location> lines;
    std::map<string, Location> symbols;
    std::map<Addr, string> labels;
    std::vector<Byte> program;
    string boot;
    void load(const Machine &, const string &path);
    bool matches(const Machine &) const;
    bool mounted(const Machine &) const;
};
struct Instruction {
    Addr pc{}, size{};
    Word word{}, extension{};
    string text{}, symbol{};
    const Location *source{};
};
string decode(Addr pc, Word word, Word ext);
struct Condition {
    enum Field { Always, Register, Flag, ByteAt, WordAt } field = Always;
    Addr index{};
    string expression, op;
    Word value{};
    Condition() = default;
    explicit Condition(const string &);
    bool matches(const Machine &, int) const;
};
struct Breakpoint {
    unsigned id;
    int core;
    std::vector<Addr> addresses;
    Condition test;
    string target;
};
struct Watch {
    unsigned id;
    Addr start, end;
    string mode, actor;
};
struct Transaction {
    Tick id{}, tick{};
    Actor actor{};
    Addr address{};
    unsigned size{};
    bool store{};
    int old{};
    Word value{};
};
struct Stop {
    string reason;
    int core = -1;
    Addr pc{};
    Tick elapsed{};
    bool retired{};
    unsigned id{};
    std::optional<Transaction> transaction{};
};
enum class Action {
    Continue,
    Step,
    Next,
    Out,
    Until,
    Cursor,
    TickOnce,
    Run,
    Change,
    When,
    Profile
};
struct Session : private Observer {
    explicit Session(Machine &machine) : m(machine) {}
    Machine &m;
    SourceMap map;
    std::map<string, Tick> legacy;
    std::vector<Breakpoint> breaks;
    std::vector<Watch> watches;
    Stop stop;
    void loadMap(const string &);
    void rewind();
    void inherit(Session &previous);
    Addr address(const string &) const;
    std::vector<Addr> resolve(const string &) const;
    Instruction instruction(Addr) const;
    unsigned addBreak(int core, const string &target, const string &condition = {});
    unsigned addWatch(string mode, Addr address, Tick size, string actor = "all");
    Stop advance(Action, Tick limit, int core = 0, Addr target = 0, Word value = 0);
    bool active() const { return !breaks.empty() || !watches.empty() || capacity; }
    void traceStart(string actor, Tick size);
    bool tracing() const { return capacity != 0; }
    void traceStop() { capacity = 0; }
    std::deque<string> trace;
    Tick lost{};
    string devices(const string &) const;
    string state(const string &reason, bool detail = false) const;
    string list(bool watch) const;

  private:
    bool beforeFetch(int) override;
    void access(Actor, Addr, unsigned, bool, int, Word) override;
    void trap(int, int, int) override;
    const char *completion() const;
    void log(string);
    void retire(int, const CPU &, Tick);
    unsigned nextID = 1;
    Tick serial{}, capacity{};
    string filter;
    std::set<unsigned> skipped;
    int skipCore = -1;
    Addr skipPC{};
    bool verified{};
    Action action{};
    int selected{};
    Tick startRetired{};
    Addr destination{}, stack{};
};
} // namespace fm::debug
