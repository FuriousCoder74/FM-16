// FM-16 OS for Raspberry Pi: shared host services.
#pragma once
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace pi {

// The FAT boot partition holds firmware, settings, disks and saves.
constexpr const char *bootDir = "/boot";
constexpr const char *homeDir = "/boot/FM16";
constexpr const char *disksDir = "/boot/FM16/Disks";
constexpr const char *savesDir = "/boot/FM16/Saves";
constexpr const char *logsDir = "/boot/FM16/Logs";
constexpr const char *settingsFile = "/boot/FM16/fm16.txt";

// Exit codes from the emulator process to init.
enum Exit { PowerOff = 0, Reboot = 10, Failure = 1 };

void log(const char *format, ...) __attribute__((format(printf, 1, 2)));
void openLog(const char *path);

// key = value lines; '#' starts a comment. Keys are case-insensitive.
struct Settings {
    std::map<std::string, std::string> values;
    void load(const char *path);
    std::string text(const std::string &key, const std::string &fallback) const;
    double number(const std::string &key, double fallback) const;
    bool flag(const std::string &key, bool fallback) const;
};

std::vector<std::uint8_t> readFile(const std::string &path, size_t limit);
// Write to a temporary file, fsync, then rename over the destination.
bool publish(const std::string &path, const std::vector<std::uint8_t> &bytes, bool replace);
bool exists(const std::string &path);
std::vector<std::string> listDir(const std::string &dir, const std::string &suffix);
double now(); // monotonic seconds

} // namespace pi
