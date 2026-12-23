#include "host.hpp"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <fcntl.h>
#include <fstream>
#include <mutex>
#include <sys/stat.h>
#include <unistd.h>

namespace pi {
namespace {
// The saver, audio and display threads log too.
std::mutex logLock;
FILE *logFile;
std::string early; // lines logged before the boot partition was mounted

std::string trim(std::string s) {
    auto space = [](unsigned char c) { return std::isspace(c); };
    s.erase(s.begin(), std::find_if_not(s.begin(), s.end(), space));
    s.erase(std::find_if_not(s.rbegin(), s.rend(), space).base(), s.end());
    return s;
}

std::string lower(std::string s) {
    for (auto &c : s) c = char(std::tolower((unsigned char)c));
    return s;
}
} // namespace

void openLog(const char *path) {
    std::lock_guard g(logLock);
    if (logFile) fclose(logFile);
    logFile = fopen(path, "a");
    if (logFile && !early.empty()) fputs(early.c_str(), logFile);
    if (logFile) {
        fflush(logFile);
        fsync(fileno(logFile));
        // A new file's directory entry on vfat (and a rotation's rename) only
        // reaches the card with a file-system-wide sync. Without it, lines
        // fdatasynced later are unreachable after a pulled power cable.
        sync();
    }
    early.clear();
}

void log(const char *format, ...) {
    char line[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    fprintf(stderr, "fm16: %s\n", line);
    char stamped[1100];
    snprintf(stamped, sizeof stamped, "[%9.3f] %s\n", now(), line);
    std::lock_guard g(logLock);
    if (logFile) {
        // Few lines per session; make each one survive a pulled power cable.
        fputs(stamped, logFile);
        fflush(logFile);
        fdatasync(fileno(logFile));
    } else if (early.size() < 16384) {
        early += stamped;
    }
}

void Settings::load(const char *path) {
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (auto hash = line.find('#'); hash != std::string::npos) line.resize(hash);
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        auto key = lower(trim(line.substr(0, eq)));
        if (!key.empty()) values[key] = trim(line.substr(eq + 1));
    }
}

std::string Settings::text(const std::string &key, const std::string &fallback) const {
    auto it = values.find(key);
    return it == values.end() || it->second.empty() ? fallback : it->second;
}

double Settings::number(const std::string &key, double fallback) const {
    auto value = text(key, "");
    char *end = nullptr;
    double d = std::strtod(value.c_str(), &end);
    return value.empty() || *end ? fallback : d;
}

bool Settings::flag(const std::string &key, bool fallback) const {
    auto value = lower(text(key, ""));
    if (value == "yes" || value == "on" || value == "true" || value == "1") return true;
    if (value == "no" || value == "off" || value == "false" || value == "0") return false;
    return fallback;
}

std::vector<std::uint8_t> readFile(const std::string &path, size_t limit) {
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return {};
    struct stat st{};
    std::vector<std::uint8_t> bytes;
    if (!fstat(fd, &st) && st.st_size > 0 && size_t(st.st_size) <= limit) {
        bytes.resize(size_t(st.st_size));
        size_t done = 0;
        while (done < bytes.size()) {
            auto n = read(fd, bytes.data() + done, bytes.size() - done);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) break;
            done += size_t(n);
        }
        if (done != bytes.size()) bytes.clear();
    }
    close(fd);
    return bytes;
}

bool publish(const std::string &path, const std::vector<std::uint8_t> &bytes, bool replace) {
    if (!replace && exists(path)) return false;
    auto temp = path + ".tmp";
    int fd = open(temp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return false;
    size_t done = 0;
    while (done < bytes.size()) {
        auto n = write(fd, bytes.data() + done, bytes.size() - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        done += size_t(n);
    }
    bool ok = done == bytes.size() && !fsync(fd);
    ok = !close(fd) && ok;
    if (ok && !rename(temp.c_str(), path.c_str())) {
        // vfat does not persist a rename on directory fsync. Flush the whole
        // file system so the new entry survives a pulled power cable.
        sync();
        return true;
    }
    unlink(temp.c_str());
    return false;
}

bool exists(const std::string &path) {
    struct stat st{};
    return !stat(path.c_str(), &st);
}

std::vector<std::string> listDir(const std::string &dir, const std::string &suffix) {
    std::vector<std::string> names;
    if (DIR *d = opendir(dir.c_str())) {
        while (auto *e = readdir(d)) {
            std::string name = e->d_name;
            if (name.empty() || name[0] == '.') continue;
            if (name.size() > suffix.size() &&
                lower(name.substr(name.size() - suffix.size())) == lower(suffix))
                names.push_back(name);
        }
        closedir(d);
    }
    std::sort(names.begin(), names.end(), [](auto &a, auto &b) { return lower(a) < lower(b); });
    return names;
}

double now() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

} // namespace pi
