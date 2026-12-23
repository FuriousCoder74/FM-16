#include "audio.hpp"
#include "host.hpp"
#include <algorithm>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <sound/asound.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace pi {
namespace {
constexpr unsigned sourceRate = 22050;

snd_mask *mask(snd_pcm_hw_params &p, int n) {
    return &p.masks[n - SNDRV_PCM_HW_PARAM_FIRST_MASK];
}
snd_interval *interval(snd_pcm_hw_params &p, int n) {
    return &p.intervals[n - SNDRV_PCM_HW_PARAM_FIRST_INTERVAL];
}
void init(snd_pcm_hw_params &p) {
    std::memset(&p, 0, sizeof p);
    for (int n = SNDRV_PCM_HW_PARAM_FIRST_MASK; n <= SNDRV_PCM_HW_PARAM_LAST_MASK; ++n)
        std::memset(mask(p, n)->bits, 0xff, sizeof mask(p, n)->bits);
    for (int n = SNDRV_PCM_HW_PARAM_FIRST_INTERVAL; n <= SNDRV_PCM_HW_PARAM_LAST_INTERVAL; ++n) {
        interval(p, n)->min = 0;
        interval(p, n)->max = UINT_MAX;
    }
    p.rmask = ~0u;
    p.info = ~0u;
}
void setMask(snd_pcm_hw_params &p, int n, unsigned bit) {
    auto *m = mask(p, n);
    std::memset(m->bits, 0, sizeof m->bits);
    m->bits[bit >> 5] |= 1u << (bit & 31);
}
void setInt(snd_pcm_hw_params &p, int n, unsigned value) {
    auto *i = interval(p, n);
    i->min = i->max = value;
    i->integer = 1;
}
void setMin(snd_pcm_hw_params &p, int n, unsigned value) {
    interval(p, n)->min = value;
}

std::string cardId(int card) {
    std::ifstream in("/proc/asound/card" + std::to_string(card) + "/id");
    std::string id;
    std::getline(in, id);
    return id;
}

bool isUsb(int card) {
    return exists("/proc/asound/card" + std::to_string(card) + "/usbid");
}
} // namespace

bool Audio::open(int card, int device) {
    auto path = "/dev/snd/pcmC" + std::to_string(card) + "D" + std::to_string(device) + "p";
    fd = ::open(path.c_str(), O_RDWR | O_CLOEXEC);
    if (fd < 0) return false;
    // HDMI on vc4 accepts only IEC958 subframes. Others usually take S16.
    const unsigned formats[] = {SNDRV_PCM_FORMAT_S16_LE, SNDRV_PCM_FORMAT_S32_LE,
                                SNDRV_PCM_FORMAT_IEC958_SUBFRAME_LE};
    const unsigned rates[] = {48000, 44100, 32000, 96000, 22050};
    for (unsigned f : formats)
        for (unsigned r : rates) {
            snd_pcm_hw_params p;
            init(p);
            setMask(p, SNDRV_PCM_HW_PARAM_ACCESS, SNDRV_PCM_ACCESS_RW_INTERLEAVED);
            setMask(p, SNDRV_PCM_HW_PARAM_FORMAT, f);
            setMask(p, SNDRV_PCM_HW_PARAM_SUBFORMAT, SNDRV_PCM_SUBFORMAT_STD);
            setInt(p, SNDRV_PCM_HW_PARAM_CHANNELS, 2);
            setInt(p, SNDRV_PCM_HW_PARAM_RATE, r);
            setMin(p, SNDRV_PCM_HW_PARAM_PERIOD_SIZE, r / 50); // >= 20 ms
            setMin(p, SNDRV_PCM_HW_PARAM_PERIODS, 3);
            if (ioctl(fd, SNDRV_PCM_IOCTL_HW_REFINE, &p)) continue;
            if (ioctl(fd, SNDRV_PCM_IOCTL_HW_PARAMS, &p)) continue;
            format = f;
            rate = r;
            period = interval(p, SNDRV_PCM_HW_PARAM_PERIOD_SIZE)->min;
            buffer = interval(p, SNDRV_PCM_HW_PARAM_BUFFER_SIZE)->min;
            snd_pcm_sw_params sw{};
            sw.tstamp_mode = SNDRV_PCM_TSTAMP_NONE;
            sw.period_step = 1;
            sw.avail_min = period;
            sw.start_threshold = period * 2;
            sw.stop_threshold = buffer;
            sw.boundary = buffer;
            while (sw.boundary * 2 <= (unsigned long)(LONG_MAX - buffer)) sw.boundary *= 2;
            if (ioctl(fd, SNDRV_PCM_IOCTL_SW_PARAMS, &sw) || ioctl(fd, SNDRV_PCM_IOCTL_PREPARE)) {
                log("audio: %s refused setup: %s", path.c_str(), strerror(errno));
                break;
            }
            description = "alsa " + cardId(card) + " " + std::to_string(rate) + " Hz " +
                          (f == SNDRV_PCM_FORMAT_S16_LE   ? "S16"
                           : f == SNDRV_PCM_FORMAT_S32_LE ? "S32"
                                                          : "IEC958") +
                          " period " + std::to_string(period) + "/" + std::to_string(buffer);
            // IEC 60958 consumer status: PCM, no copyright, original, sample rate.
            std::memset(status, 0, sizeof status);
            status[0] = 0x04;
            status[1] = 0x82;
            status[3] = rate == 44100 ? 0x00 : rate == 32000 ? 0x03 : rate == 96000 ? 0x0a : 0x02;
            return true;
        }
    close(fd);
    fd = -1;
    return false;
}

bool Audio::start(const std::string &choice, double volume) {
    gain = int(std::clamp(volume, 0.0, 200.0) * 256 / 100);
    if (choice == "none") return false;
    // Cards register asynchronously after their modules load.
    std::vector<std::pair<int, int>> devices;
    for (int attempt = 0; attempt < 30 && devices.empty(); ++attempt) {
        for (int c = 0; c < 8; ++c)
            for (int d = 0; d < 4; ++d)
                if (exists("/dev/snd/pcmC" + std::to_string(c) + "D" + std::to_string(d) + "p"))
                    devices.push_back({c, d});
        if (devices.empty()) usleep(100000);
    }
    auto rank = [&](int card) {
        auto id = cardId(card);
        bool hdmi = id.rfind("vc4hdmi", 0) == 0;
        if (choice != "auto") {
            if (choice == "usb") return isUsb(card) ? 0 : 9;
            if (choice == "hdmi") return hdmi ? 0 : 9;
            if (choice == "headphones") return id == "Headphones" ? 0 : 9;
            return id == choice ? 0 : 9;
        }
        if (isUsb(card)) return 0;
        if (hdmi) return id == "vc4hdmi0" || id == "vc4hdmi" ? 1 : 2;
        if (id == "Headphones") return 3;
        return 4;
    };
    std::stable_sort(devices.begin(), devices.end(),
                     [&](auto a, auto b) { return rank(a.first) < rank(b.first); });
    for (auto [card, device] : devices) {
        if (rank(card) >= 9) continue;
        if (open(card, device)) {
            log("audio: %s", description.c_str());
            running = true;
            worker = std::thread([this] { run(); });
            return true;
        }
        log("audio: card %d (%s) unavailable", card, cardId(card).c_str());
    }
    log("audio: no output device");
    return false;
}

void Audio::stop() {
    if (running.exchange(false)) {
        wake.notify_all();
        worker.join();
    }
    if (fd >= 0) {
        ioctl(fd, SNDRV_PCM_IOCTL_DROP);
        close(fd);
        fd = -1;
    }
}

void Audio::push(const std::int16_t *samples, size_t frames) {
    if (!running) return;
    std::lock_guard guard(lock);
    // Keep at most half a second queued if the output stalls.
    size_t limit = sourceRate;
    queue.insert(queue.end(), samples, samples + frames * 2);
    if (queue.size() > limit) {
        size_t drop = (queue.size() - limit / 2) & ~size_t(1);
        queue.erase(queue.begin(), queue.begin() + drop);
    }
    wake.notify_one();
}

void Audio::clear() {
    std::lock_guard guard(lock);
    queue.clear();
    position = 0;
}

// alsa-lib's iec958 plugin layout: preamble in bits 0-3, 24-bit audio in 4-27,
// channel status in bit 30 and even parity over bits 4-30 in bit 31.
void Audio::encode(const std::int16_t *in, size_t frames, std::vector<std::uint8_t> &out) {
    out.resize(frames * 8);
    auto *words = reinterpret_cast<std::uint32_t *>(out.data());
    for (size_t i = 0; i < frames; ++i) {
        bool bit = status[iecFrame >> 3] >> (iecFrame & 7) & 1;
        for (int ch = 0; ch < 2; ++ch) {
            std::uint32_t data = (std::uint32_t(std::uint16_t(in[i * 2 + ch])) << 16) >> 4;
            data &= ~0xfu;
            if (bit) data |= 0x40000000u;
            if (__builtin_parity(data & 0x7ffffff0u)) data |= 0x80000000u;
            data |= ch ? 0x04 : iecFrame ? 0x02 : 0x08; // Y, X or block-start Z
            words[i * 2 + ch] = data;
        }
        iecFrame = (iecFrame + 1) % 192;
    }
}

void Audio::run() {
    std::vector<std::int16_t> mixed(period * 2);
    std::vector<std::uint8_t> bytes;
    // Hold about three output periods of input to absorb frame jitter.
    const double target = 3.0 * period * sourceRate / rate;
    double step = double(sourceRate) / rate;
    while (running) {
        {
            std::unique_lock guard(lock);
            double available = queue.size() / 2.0 - position;
            // Nudge the resampling ratio to hold the queue near its target.
            double error = std::clamp((available - target) / target, -1.0, 1.0);
            step = double(sourceRate) / rate * (1 + error * 0.004);
            for (unsigned i = 0; i < period; ++i) {
                size_t frames = queue.size() / 2;
                size_t a = size_t(position);
                if (a + 1 >= frames) {
                    // Underrun: hold the last sample to avoid a click.
                    if (frames) {
                        mixed[i * 2] = queue[(frames - 1) * 2];
                        mixed[i * 2 + 1] = queue[(frames - 1) * 2 + 1];
                    } else {
                        mixed[i * 2] = mixed[i * 2 + 1] = 0;
                    }
                    continue;
                }
                double t = position - a;
                for (int ch = 0; ch < 2; ++ch) {
                    double v = queue[a * 2 + ch] * (1 - t) + queue[(a + 1) * 2 + ch] * t;
                    mixed[i * 2 + ch] = std::int16_t(std::clamp(int(v) * gain / 256, -32768, 32767));
                }
                position += step;
            }
            size_t consumed = std::min(size_t(position), queue.size() / 2 ? queue.size() / 2 - 1 : 0);
            queue.erase(queue.begin(), queue.begin() + consumed * 2);
            position -= consumed;
        }
        const void *data = mixed.data();
        if (format == SNDRV_PCM_FORMAT_S32_LE) {
            bytes.resize(period * 8);
            auto *w = reinterpret_cast<std::int32_t *>(bytes.data());
            for (unsigned i = 0; i < period * 2; ++i) w[i] = std::int32_t(mixed[i]) << 16;
            data = bytes.data();
        } else if (format == SNDRV_PCM_FORMAT_IEC958_SUBFRAME_LE) {
            encode(mixed.data(), period, bytes);
            data = bytes.data();
        }
        snd_xferi x{};
        x.buf = const_cast<void *>(data);
        x.frames = period;
        if (ioctl(fd, SNDRV_PCM_IOCTL_WRITEI_FRAMES, &x)) {
            if (errno == EPIPE || errno == ESTRPIPE) {
                ioctl(fd, SNDRV_PCM_IOCTL_PREPARE);
            } else if (errno != EINTR && errno != EAGAIN) {
                log("audio: write failed: %s", strerror(errno));
                usleep(100000);
            }
        }
    }
}

} // namespace pi
