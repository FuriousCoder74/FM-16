#pragma once
#include "host.hpp"
#include "machine.hpp"
#include <filesystem>
#include <fstream>
#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

namespace pi {
// Only an explicit insert on the configured port can claim a USB volume.
// The mount belongs to this process and is never used for library files.
struct UsbDrive {
    static constexpr auto root="/tmp/furyusb";
    static constexpr auto image="/tmp/furyusb/FURYHD.F256";
    int port=-1;
    std::string sysPath,sequence;
    bool lost{};

    static std::string identity(const std::string &path) {
        std::ifstream f(path+"/diskseq");
        std::string id;
        f>>id;
        return id;
    }

    std::string insert(fm::Machine &m,int k,bool writes) {
        namespace fs=std::filesystem;
        if (port>=0) return "eject usb first";
        std::error_code ec;
        struct stat boot{},dev{};
        if (stat(bootDir,&boot)) return "no boot device";
        std::string candidate;
        for (const auto &entry:fs::directory_iterator("/sys/class/block",ec)) {
            auto real=fs::canonical(entry.path(),ec);
            if (ec || real.string().find("/usb")==std::string::npos ||
                !fs::exists(real/"partition",ec)) continue;
            auto disk=real.parent_path();
            auto device="/dev/"+real.filename().string();
            if (stat(device.c_str(),&dev) || !S_ISBLK(dev.st_mode) || dev.st_rdev==boot.st_dev) continue;
            // Exclude the whole boot disk, including any other partitions.
            bool bootDisk=false;
            for (const auto &sibling:fs::directory_iterator(disk,ec)) {
                struct stat s{};
                auto node="/dev/"+sibling.path().filename().string();
                if (!stat(node.c_str(),&s) && S_ISBLK(s.st_mode) && s.st_rdev==boot.st_dev)
                    bootDisk=true;
            }
            if (bootDisk || ec) continue;
            if (!candidate.empty()) return "connect one usb partition only";
            candidate=device;
            sysPath=disk.string();
            sequence=identity(sysPath);
        }
        if (candidate.empty() || sequence.empty()) return "no usb partition";
        if (mkdir(root,0700) && errno!=EEXIST) return "usb mount directory error";
        auto flags=MS_NOEXEC|MS_NODEV|MS_NOSUID|MS_NOATIME;
        if (!writes || mount(candidate.c_str(),root,"vfat",flags,"flush,errors=remount-ro")) {
            writes=false;
            if (mount(candidate.c_str(),root,"vfat",flags|MS_RDONLY,nullptr)) return "cannot mount usb fat32";
        }
        port=k;
        if (identity(sysPath)!=sequence || !m.mountDrive(k,fs::path(image),writes)) {
            release();
            return "need 256 mib FURYHD.F256";
        }
        lost=false;
        return writes ? "usb hd writable" : "usb hd read only";
    }

    bool release() {
        if (port<0) return true;
        if (umount(root)) return false;
        port=-1;
        return true;
    }

    std::string poll(fm::Machine &m) {
        if (port<0) return {};
        if (!m.drives[port].type) return release() ? "usb unmounted" : "usb unmount failed";
        if (identity(sysPath)==sequence) return {};
        lost=m.drives[port].dirty || m.cards[port].active;
        m.installCard(port,fm::Machine::FuryDrive);
        m.drives[port].model=2;
        m.cards[port].error=7;
        m.linkEvent(port,4);
        release();
        return lost ? "usb removed - writes may be lost" : "usb removed";
    }
};
} // namespace pi
