// Audio driver: ALSA PCM through raw kernel ioctls (no alsa-lib).
#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace pi {

class Audio {
public:
    // choice: auto, hdmi, headphones, usb, none, or an ALSA card id.
    bool start(const std::string &choice, double volume);
    void stop();
    ~Audio() { stop(); }
    // Queue interleaved stereo samples at 22050 Hz.
    void push(const std::int16_t *samples, size_t frames);
    void clear();
    std::string description = "no audio";

private:
    int fd = -1;
    unsigned rate = 48000, period = 1024, buffer = 4096, format = 0;
    int gain = 256; // 8.8 fixed point
    std::thread worker;
    std::atomic<bool> running{false};
    std::mutex lock;
    std::condition_variable wake;
    std::vector<std::int16_t> queue; // interleaved 22050 Hz input
    double position = 0;             // fractional read position in frames
    unsigned iecFrame = 0;
    std::uint8_t status[24]{};
    bool open(int card, int device);
    void run();
    void encode(const std::int16_t *in, size_t frames, std::vector<std::uint8_t> &out);
};

} // namespace pi
