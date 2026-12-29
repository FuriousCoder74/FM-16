#pragma once
#include "machine.hpp"
#include <string_view>

namespace fm {
// Physical IDs only. The ROM decides which attached media can boot.
class BootOrder {
    std::vector<Byte> order{0};

public:
    static constexpr Addr record = RAM + 0xff00;
    static constexpr std::array<std::string_view, 5> names{
        "internal", "link1", "link2", "link3", "link4"
    };

    int priority(Byte id) const {
        auto it = std::find(order.begin(), order.end(), id);
        return it == order.end() ? 0 : int(it - order.begin()) + 1;
    }
    void toggle(Byte id) {
        if (id >= names.size()) throw std::invalid_argument("invalid boot device");
        if (priority(id)) std::erase(order, id);
        else order.push_back(id);
    }
    void first(Byte id) {
        if (id >= names.size()) throw std::invalid_argument("invalid boot device");
        std::erase(order, id);
        order.insert(order.begin(), id);
    }
    static BootOrder parse(std::string_view text) {
        BootOrder result;
        result.order.clear();
        if (text == "ready") return result;
        for (;;) {
            auto comma = text.find(',');
            auto name = text.substr(0, comma);
            auto it = std::find(names.begin(), names.end(), name);
            auto id = Byte(it - names.begin());
            if (it == names.end() || result.priority(id))
                throw std::invalid_argument("expected ready or a unique list of internal,link1,link2,link3,link4");
            result.order.push_back(id);
            if (comma == text.npos) return result;
            text.remove_prefix(comma + 1);
        }
    }
    std::string text() const {
        std::string out;
        for (auto id : order) {
            if (!out.empty()) out += ',';
            out += names[id];
        }
        return out.empty() ? "ready" : out;
    }
    void apply(Machine &m, bool ready = false) const {
        if (m.ticks || m.pendingStep) throw std::logic_error("boot order requires a fresh machine");
        std::array<Byte, 16> bytes{'F','M','B','O', 1, 16};
        if (ready || order.empty()) bytes[6] = 1;
        else {
            bytes[7] = Byte(order.size());
            std::copy(order.begin(), order.end(), bytes.begin() + 8);
        }
        std::copy(bytes.begin(), bytes.end(), m.mem.begin() + record);
    }
};
} // namespace fm
