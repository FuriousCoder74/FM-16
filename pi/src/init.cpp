// PID 1 for FM-16 OS: bring up the kernel interfaces, load drivers, mount the
// boot partition and supervise the emulator until the user powers off.
#include "host.hpp"
#include "display.hpp"
#include "splash.hpp"
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <sstream>
#include <sys/klog.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace pi {
namespace {
volatile sig_atomic_t request; // 0 none, SIGINT reboot, SIGTERM/SIGUSR2 power off

void onSignal(int sig) { request = sig; }

void say(const char *text) {
    // Before the boot partition is mounted, only the console sees progress.
    // Back to the text console, which the logo hid.
    consoleGraphics(false);
    write(2, text, strlen(text));
}

// The logo, with the console in graphics mode so kernel messages cannot draw over it.
void splash() {
    if (splashFramebuffer("/dev/fb0")) consoleGraphics(true);
}

void loadModules() {
    utsname u{};
    uname(&u);
    std::string dir = std::string("/lib/modules/") + u.release;
    std::ifstream list(dir + "/load.list");
    std::string name;
    int loaded = 0;
    while (std::getline(list, name)) {
        if (name.empty()) continue;
        int fd = open((dir + "/" + name).c_str(), O_RDONLY | O_CLOEXEC);
        if (fd < 0) {
            log("module %s missing", name.c_str());
            continue;
        }
        if (syscall(SYS_finit_module, fd, "", 0) && errno != EEXIST)
            log("module %s: %s", name.c_str(), strerror(errno));
        else
            ++loaded;
        close(fd);
    }
    log("kernel %s: loaded %d driver modules", u.release, loaded);
}

// The firmware boots from a FAT partition. Find the one holding FM16/.
bool mountBoot() {
    for (int attempt = 0; attempt < 100; ++attempt) {
        std::ifstream parts("/proc/partitions");
        std::string line;
        std::vector<std::string> names;
        while (std::getline(parts, line)) {
            std::istringstream row(line);
            unsigned major, minor;
            unsigned long long blocks;
            std::string name;
            if (row >> major >> minor >> blocks >> name) names.push_back(name);
        }
        // Prefer the SD card, then USB and NVMe boot drives.
        for (const char *prefix : {"mmcblk0p", "mmcblk", "sd", "nvme"})
            for (auto &name : names) {
                if (name.rfind(prefix, 0) || !isdigit((unsigned char)name.back())) continue;
                auto dev = "/dev/" + name;
                if (mount(dev.c_str(), bootDir, "vfat", MS_NOATIME,
                          "shortname=mixed,flush,errors=remount-ro"))
                    continue;
                if (exists(homeDir)) {
                    log("boot partition %s", dev.c_str());
                    return true;
                }
                umount(bootDir);
            }
        usleep(100000);
    }
    return false;
}

void saveKernelLog(const char *name) {
    int size = klogctl(10, nullptr, 0);
    if (size <= 0) return;
    std::vector<char> text(size_t(size) + 1);
    int n = klogctl(3, text.data(), size);
    if (n <= 0) return;
    std::vector<std::uint8_t> bytes(text.begin(), text.begin() + n);
    publish(std::string(logsDir) + "/" + name, bytes, true);
}

void rotate(const std::string &path) {
    struct stat st{};
    if (!stat(path.c_str(), &st) && st.st_size > 512 * 1024)
        rename(path.c_str(), (path + ".old").c_str());
}

[[noreturn]] void finish(int how) {
    log(how == RB_AUTOBOOT ? "restarting" : "powering off");
    sync();
    umount2(bootDir, 0);
    sync();
    reboot(how);
    for (;;) pause();
}
} // namespace

int initMain() {
    mount("proc", "/proc", "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr);
    mount("sysfs", "/sys", "sysfs", MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr);
    mount("devtmpfs", "/dev", "devtmpfs", MS_NOSUID, "mode=0755");
    mount("tmpfs", "/tmp", "tmpfs", MS_NOSUID | MS_NODEV, "mode=1777");
    int console = open("/dev/console", O_RDWR | O_CLOEXEC);
    if (console >= 0) {
        dup2(console, 0);
        dup2(console, 1);
        dup2(console, 2);
        if (console > 2) close(console);
    }
    // The FM-16 logo in place of a blank screen, on the framebuffer the
    // firmware handed over; drawn again below once the display driver has
    // replaced it, until the emulator puts up its own.
    splash();
    sethostname("fm16", 4);
    // Ctrl+Alt+Del and the kernel's power-key path become signals to this process.
    reboot(RB_DISABLE_CAD);
    struct sigaction sa{};
    sa.sa_handler = onSignal;
    for (int sig : {SIGINT, SIGTERM, SIGUSR1, SIGUSR2, SIGPWR}) sigaction(sig, &sa, nullptr);

    loadModules();
    splash();
    bool mounted = mountBoot();
    if (mounted) {
        mkdir(savesDir, 0755);
        mkdir(logsDir, 0755);
        auto bootLog = std::string(logsDir) + "/boot.log";
        rotate(bootLog);
        openLog(bootLog.c_str());
        std::ifstream model("/proc/device-tree/model");
        std::string name;
        std::getline(model, name, '\0');
        log("---- FM-16 OS boot on %s ----", name.c_str());
        saveKernelLog("kernel.log");
    } else {
        say("FM-16 OS: no boot partition with an FM16 folder was found.\n");
    }

    int failures = 0;
    double windowStart = now();
    for (;;) {
        pid_t child = fork();
        if (!child) {
            sigset_t none;
            sigemptyset(&none);
            sigprocmask(SIG_SETMASK, &none, nullptr);
            for (int sig : {SIGINT, SIGTERM, SIGUSR1, SIGUSR2, SIGPWR}) signal(sig, SIG_DFL);
            execl("/init", "fm16", mounted ? nullptr : "--no-boot", nullptr);
            _exit(127);
        }
        int status = 0;
        bool forwarded = false;
        for (;;) {
            pid_t done = waitpid(-1, &status, 0);
            if (done == child) break;
            if (done < 0 && errno == EINTR && request && !forwarded) {
                // Let the emulator save its disk before the power goes.
                kill(child, SIGTERM);
                forwarded = true;
            }
        }
        if (request == SIGINT) finish(RB_AUTOBOOT);
        if (request) finish(RB_POWER_OFF);
        if (WIFEXITED(status) && WEXITSTATUS(status) == PowerOff) finish(RB_POWER_OFF);
        if (WIFEXITED(status) && WEXITSTATUS(status) == Reboot) finish(RB_AUTOBOOT);
        log("emulator stopped (status %d, signal %d)", WIFEXITED(status) ? WEXITSTATUS(status) : -1,
            WIFSIGNALED(status) ? WTERMSIG(status) : 0);
        if (mounted) saveKernelLog("kernel-after-failure.log");
        if (now() - windowStart > 60) {
            windowStart = now();
            failures = 0;
        }
        if (++failures >= 5) {
            say("FM-16 OS: the emulator keeps failing. See FM16/Logs on the SD card.\n"
                "Powering off in 60 seconds.\n");
            sleep(60);
            finish(RB_POWER_OFF);
        }
        sleep(1);
    }
}

} // namespace pi
