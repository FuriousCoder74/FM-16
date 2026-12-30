#include "setup.hpp"
#include <charconv>
#include <cstring>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <io.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/ioctl.h>
#include <linux/msdos_fs.h>
#include <sys/syscall.h>
#include <fcntl.h>
#endif
#endif

namespace fm {
namespace fs = std::filesystem;
namespace {
void require(bool ok) {
    if (!ok) throw std::runtime_error("Invalid FM-16 setup. Start with defaults or reset saved setup.");
}

std::string fileIdentity(FILE *f) {
    std::ostringstream id;
#ifdef _WIN32
    BY_HANDLE_FILE_INFORMATION info{};
    auto handle = reinterpret_cast<HANDLE>(_get_osfhandle(_fileno(f)));
    if (!GetFileInformationByHandle(handle, &info)) return {};
    id << info.dwVolumeSerialNumber << '-' << info.nFileIndexHigh << '-' << info.nFileIndexLow
       << '-' << info.ftCreationTime.dwHighDateTime << '-' << info.ftCreationTime.dwLowDateTime;
#else
    struct stat info{};
    if (fstat(fileno(f), &info)) return {};
#ifdef __linux__
    // VFAT inode numbers can change on remount. Bind to the partition and
    // file creation time instead. Refuse persistence without a birth time.
    unsigned volume = 0;
    if (ioctl(fileno(f), FAT_IOCTL_GET_VOLUME_ID, &volume) == 0) {
        struct statx x{};
        if (syscall(SYS_statx, fileno(f), "", AT_EMPTY_PATH, STATX_BTIME, &x) ||
            !(x.stx_mask & STATX_BTIME)) return {};
        id << "fat-" << volume << '-' << x.stx_btime.tv_sec << '-' << x.stx_btime.tv_nsec;
        return id.str();
    }
#endif
    id << info.st_dev << '-' << info.st_ino;
#ifdef __APPLE__
    id << '-' << info.st_birthtimespec.tv_sec << '-' << info.st_birthtimespec.tv_nsec;
#endif
#endif
    return id.str();
}

Setup::Image describe(Machine::LinkDrive &d, bool writable) {
    static constexpr Byte header[] = {70,85,82,89,70,83,50,0,2,0,0,2,0,0,8,0,16,0,2,0,
                                    1,0,0,0,128,0,0,0,144,0,0,0,247,127,0,0,0,0,0,0};
    std::array<Byte,512> sector{};
    if (!d.file || d.type != 2 || (writable && !d.writable) || !d.block(0,false,sector.data()) ||
        !std::equal(std::begin(header),std::end(header),sector.begin()))
        throw std::runtime_error("Mount a valid HD-256 working image first.");
    auto id = fileIdentity(d.file.get());
    auto serial = pair(read(&sector[52]), read(&sector[54]));
    if (id.empty() || !serial) throw std::runtime_error("Cannot verify this image's file identity and serial.");
    return {fs::absolute(d.path), id, serial, writable};
}

// One bounded value in fm16.txt on Pi, the same schema in a per-user file
// on desktops. Encode UTF-8 paths to avoid quoting and comment ambiguity.
std::string encode(const Setup &s) {
    std::ostringstream out;
    out << "1 " << s.boot.text() << ' ' << s.filter << ' ' << s.keypad << ' ' << s.speed << ' ' << s.volume;
    for (const auto &slot : s.slots) {
        out << ' ' << slot.card;
        if (!slot.image) { out << " -"; continue; }
        const auto &i = *slot.image;
        out << (i.writable ? " rw " : " ro ") << i.identity << ' ' << i.serial << ' ';
        constexpr char digits[] = "0123456789abcdef";
        for (auto c : i.path.u8string()) out << digits[c >> 4] << digits[c & 15];
    }
    return out.str();
}

Setup decode(std::string value) {
    Setup s;
    std::istringstream in(value);
    std::string version, order;
    require(bool(in >> version >> order >> s.filter >> s.keypad >> s.speed >> s.volume));
    require(version == "1" && s.filter >= 0 && s.filter <= 4 && s.volume >= 0 && s.volume <= 200);
    s.boot = BootOrder::parse(order);
    for (auto &slot : s.slots) {
        std::string mode, hex;
        require(bool(in >> slot.card >> mode) && slot.card >= 0 && slot.card <= 9);
        if (mode == "-") continue;
        require(mode == "ro" || mode == "rw");
        Setup::Image image;
        image.writable = mode == "rw";
        require(bool(in >> image.identity >> image.serial >> hex) && image.serial);
        require(image.identity.size() <= 128 && hex.size() <= 65536 && !(hex.size() % 2));
        std::u8string path;
        for (size_t i = 0; i < hex.size(); i += 2) {
            unsigned n = 0;
            auto end = hex.data()+i+2;
            auto result = std::from_chars(end-2,end,n,16);
            require(result.ec == std::errc{} && result.ptr == end && n);
            path.push_back(char8_t(n));
        }
        image.path = fs::path(path);
        require(image.path.is_absolute());
        for (const auto &other : s.slots)
            require(!other.image || (other.image->identity != image.identity && other.image->path != image.path));
        slot.image = image;
    }
    require(encode(s) == value);
    return s;
}

constexpr std::string_view key = "fm16_setup";
struct Document {
    std::string raw, other;
    std::optional<std::string> value;
    bool duplicate{};
    explicit Document(const fs::path &file) {
        if (!fs::exists(file)) return;
        require(fs::is_regular_file(file) && fs::file_size(file) <= 512*1024);
        std::ifstream f(file, std::ios::binary);
        raw.resize(fs::file_size(file));
        require(bool(f.read(raw.data(),raw.size())));
        size_t pos = 0;
        while (pos < raw.size()) {
            auto end = raw.find('\n',pos);
            if (end == raw.npos) end = raw.size(); else ++end;
            auto line = raw.substr(pos,end-pos);
            pos = end;
            auto start = line.find_first_not_of(" \t");
            if (start == line.npos || line.compare(start,key.size(),key) ||
                line.substr(start+key.size()).find_first_of(" \t=") != 0) {
                other += line;
                continue;
            }
            auto eq = line.find_first_not_of(" \t",start+key.size());
            if (value) duplicate = true;
            if (eq == line.npos || line[eq] != '=') { value = ""; continue; }
            auto v = line.substr(eq+1);
            v.erase(v.find_last_not_of(" \r\n\t")+1);
            v.erase(0,v.find_first_not_of(" \t"));
            value = v;
        }
    }
};

// Use an exclusive sibling temporary, flush it and atomically replace the
// settings file. A failed publish never touches the active setup or an HD.
void publish(const fs::path &file, const std::string &bytes) {
    if (!file.parent_path().empty()) fs::create_directories(file.parent_path());
    auto tmp = file;
#ifdef _WIN32
    tmp += ".tmp-" + std::to_string(GetCurrentProcessId());
    auto f = _wfopen(tmp.c_str(),L"wbx");
#else
    tmp += ".tmp-" + std::to_string(getpid());
    auto f = std::fopen(tmp.c_str(),"wbx");
#endif
    if (!f) throw std::runtime_error("Cannot create the FM-16 settings file.");
    bool ok = std::fwrite(bytes.data(),1,bytes.size(),f)==bytes.size() && !std::fflush(f);
#ifdef _WIN32
    ok = ok && !_commit(_fileno(f));
#else
    ok = ok && !fsync(fileno(f));
#endif
    ok = !std::fclose(f) && ok;
#ifdef _WIN32
    if (ok && MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return;
#else
    if (ok && !std::rename(tmp.c_str(),file.c_str())) return;
#endif
    std::error_code ec;
    fs::remove(tmp,ec);
    throw std::runtime_error("Cannot save FM-16 settings. Check access and free space.");
}
} // namespace

bool canChangeWriteAccess(const Machine &m, int device) {
    // Do not interrupt a multi-sector ROM transaction between controller
    // commands. At READY the monitor sleeps waiting for keyboard input.
    const auto &cpu = m.cpu[0];
    if (m.record || (m.ticks && cpu.pc >= ROM && cpu.stage != Stopped && !cpu.blocked))
        return false;
    if (!device)
        return m.disk.image.size() == 33554432 && !m.disk.busy;
    if (device < 1 || device > 4)
        return false;
    const auto &card = m.cards[device - 1];
    return card.id == Machine::FuryDrive && m.drives[device - 1].type && !card.active;
}

bool setWriteAccess(Machine &m, int device, bool writable, const fs::path &internalPath) {
    if (!canChangeWriteAccess(m, device))
        return false;
    auto &access = device ? m.drives[device - 1].writable : m.disk.writable;
    if (access == writable)
        return true;
    if (!device) {
        if (m.disk.dirty)
            return false;
        if (writable) {
            // Enabling writes must never let a stale in-memory image replace
            // edits made on the host while it was mounted read-only.
            std::error_code ec;
            if (!fs::is_regular_file(internalPath, ec))
                return false;
            std::fstream file(internalPath, std::ios::binary | std::ios::in | std::ios::out);
            std::array<char, 65536> bytes;
            for (size_t i = 0; i < m.disk.image.size(); i += bytes.size()) {
                if (!file.read(bytes.data(), bytes.size()) ||
                    std::memcmp(bytes.data(), m.disk.image.data() + i, bytes.size()))
                    return false;
            }
            if (file.peek() != EOF || file.bad())
                return false;
        }
        access = writable;
        m.event(512);
        return true;
    }

    auto &d = m.drives[device - 1];
    if (!d.flush())
        return false;
    if (d.file) {
        // Keep the original handle until the new one has been verified.
        // A new file at the same path is a different disk, even at equal size.
        auto next = d.openImage(d.path, writable);
        if (!next)
            return false;
        auto id = fileIdentity(d.file.get());
        if (id.empty() || id != fileIdentity(next.get()))
            return false;
        d.file = std::move(next);
    }
    access = writable;
    m.linkEvent(device - 1, 8);
    return true;
}

Setup Setup::load(const fs::path &file, Setup defaults) {
    Document d(file);
    require(!d.duplicate);
    if (d.value) return decode(*d.value);
    if (file.filename() != "fm16.txt" && fs::exists(file)) require(false);
    return defaults;
}

void Setup::save(const fs::path &file) const {
    Document d(file);
    auto next = encode(*this);
    decode(next);
    require(!d.duplicate);
    if (d.value) {
        if (*d.value == next) return;
        decode(*d.value);
        auto backup = file;
        backup += ".setup.bak";
        publish(backup,d.raw);
    }
    if (!d.other.empty() && d.other.back() != '\n') d.other += '\n';
    publish(file,d.other + std::string(key) + " = " + next + "\n");
}

void Setup::reset(const fs::path &file) {
    Document d(file);
    if (file.filename()=="fm16.txt") publish(file,d.other);
    else publish(file,std::string(key)+" = "+encode(Setup{})+"\n");
    auto backup = file;
    backup += ".setup.bak";
    if (fs::is_regular_file(backup)) fs::remove(backup);
}

void Setup::capture(const Machine &m) {
    for (int k=0;k<4;++k) {
        int id = m.cards[k].id;
        if (id == Machine::FuryDrive && m.drives[k].model == 2) ++id;
        slots[k].card = id ? id : m.samplers[k].installed ? 2 : int(m.attached[k]);
        if (slots[k].card != 9) slots[k].image.reset();
    }
}

void Setup::install(Machine &m) const {
    for (int k=0;k<4;++k) {
        auto id = slots[k].card;
        if (!id) continue;
        if (id == 1) m.attach(k,true);
        else if (id == 2) m.installSampler(k);
        else {
            m.installCard(k,Word(std::min(id, int(Machine::FuryDrive))));
            if (id == 9) m.drives[k].model=2;
        }
    }
}

void Setup::saveAttachment(const fs::path &file, Machine &m, int k) {
    auto &drive = m.drives[k];
    if (m.cards[k].id != Machine::FuryDrive || drive.model != 2) return;

    // Commit the new binding in memory only after the settings file is safe.
    // A writable mount alone authorizes writes for the current session only.
    Setup next = *this;
    next.capture(m);
    if (drive.type) {
        const auto &saved = slots[k].image;
        bool approved = saved && saved->writable && matches(m,k);
        next.remember(m,k,approved);
    } else {
        next.slots[k].image.reset();
    }
    next.save(file);
    *this = std::move(next);
}

void Setup::remember(Machine &m, int k, bool writable) {
    auto image = describe(m.drives[k],writable);
    for (int i=0;i<4;++i)
        if (i!=k && slots[i].image && (slots[i].image->identity == image.identity ||
                                       slots[i].image->path == image.path))
            throw std::runtime_error("Forget the existing startup binding for this image first.");
    slots[k].image = image;
}

bool Setup::matches(Machine &m, int k) const {
    try {
        const auto &saved = slots[k].image;
        if (!saved) return false;
        auto actual = describe(m.drives[k],saved->writable);
        return saved->identity == actual.identity && saved->serial == actual.serial;
    } catch (const std::exception &) { return false; }
}

bool Setup::restore(Machine &m, int k, bool allowWrites) const {
    const auto &saved = slots[k].image;
    if (!saved || slots[k].card != 9) return true;
    if ((saved->writable && !allowWrites) || !m.mountDrive(k,saved->path,saved->writable)) return false;
    if (matches(m,k)) return true;
    m.ejectDrive(k);
    return false;
}

std::string Setup::restoreDesktop(Machine &m) const {
    install(m);
    std::string errors;
    for (int k=0;k<4;++k)
        if (!restore(m,k)) errors += "FuryLink " + std::to_string(k+1) +
            " left empty. Check the HD file and permissions, then reinsert the image.\n";
    return errors;
}

std::string Setup::recordingHeader(Machine &m, std::string_view order) {
    std::ostringstream out;
    out << "# FM16 startup --boot " << order << " filter " << m.reg(OUTPUT_MODE) << '\n';
    auto imageHash = [&](const auto &bytes, bool writable) {
        Tick hash = 14695981039346656037ull;
        for (Byte b : bytes) hash = (hash ^ b) * 1099511628211ull;
        out << (writable ? " rw" : " ro") << " fnv1a64 " << hash;
    };
    if (!m.disk.image.empty()) {
        out << "# internal";
        imageHash(m.disk.image,m.disk.writable);
        out << '\n';
    }
    Setup setup;
    setup.capture(m);
    for (int k=0;k<4;++k) {
        auto &d=m.drives[k];
        out << "# link" << k+1 << " card " << setup.slots[k].card;
        if (d.file) {
            out << (d.writable ? " rw" : " ro");
            Tick hash{};
            if (d.backingHash(hash)) out << " fnv1a64 " << hash;
            else out << " unreadable";
        } else if (d.type) imageHash(d.image,d.writable);
        if (d.type == 2) {
            std::array<Byte,512> b{};
            if (d.block(0,false,b.data())) out << " serial " << pair(read(&b[52]),read(&b[54]));
        }
        out << '\n';
    }
    return out.str();
}
} // namespace fm
