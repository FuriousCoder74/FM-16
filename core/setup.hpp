#pragma once
#include "boot_order.hpp"
#include <optional>

namespace fm {
// Host-only preferences. No CPU, device runtime state or live capture handles.
struct Setup {
    struct Image {
        std::filesystem::path path;
        std::string identity;
        Addr serial{};
        bool writable{};
    };
    struct Slot {
        int card{}; // 0 empty, 1 loopback, 2 sampler, 3..8 hardware IDs, 9 HD-256
        std::optional<Image> image;
    };
    std::array<Slot, 4> slots{};
    BootOrder boot;
    int filter{}, volume = 100;
    bool keypad{}, speed{};

    void capture(const Machine &m);
    void install(Machine &m) const;
    // Only after a successful host insert, creation or eject. Guest eject,
    // reset, shutdown and snapshot restore must not edit the binding.
    void saveAttachment(const std::filesystem::path &file, Machine &m, int k);
    void remember(Machine &m, int k, bool writable);
    bool matches(Machine &m, int k) const;
    // Mount only on a fresh machine, never on reset or snapshot restore.
    bool restore(Machine &m, int k, bool allowWrites = true) const;
    std::string restoreDesktop(Machine &m) const;
    static std::string recordingHeader(Machine &m, std::string_view order);

    static Setup load(const std::filesystem::path &file, Setup defaults);
    void save(const std::filesystem::path &file) const;
    static void reset(const std::filesystem::path &file);
};
} // namespace fm
