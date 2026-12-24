// Background persistence of a mounted FM-16 disk image.
//
// The emulator thread submits snapshots of the guest disk; a worker thread
// writes only the 4 KiB blocks that differ from what is known to be on the
// card, then fsyncs. All shared state is guarded by one mutex. A snapshot
// counts as persisted only after its write and fsync succeed. A failed
// write leaves the known-good baseline untouched, so a retry rewrites every
// changed block, including any that were partly written before the failure.
//
// Header-only and free of Linux and FM-16 OS dependencies, so the host unit
// test (pi/tests/saver.cpp) can drive it with simulated SD card failures.
#pragma once
#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace pi {

using Image = std::vector<std::uint8_t>;

// Where disk images live. Every call runs on the saver's worker thread.
class Storage {
public:
    virtual ~Storage() = default;
    // Overwrite [offset, offset+size) ranges of an existing file of image.size()
    // bytes, then make them durable. Ranges are sorted and disjoint. Return
    // false and describe the problem in error if any step fails.
    virtual bool update(const std::string &path, const Image &image,
                        const std::vector<std::pair<size_t, size_t>> &ranges, std::string &error) = 0;
    // Durably replace the whole file with image.
    virtual bool replace(const std::string &path, const Image &image, std::string &error) = 0;
    // True if path exists as a file of exactly size bytes.
    virtual bool matches(const std::string &path, size_t size) = 0;
};

class Saver {
public:
    static constexpr size_t block = 4096;

    struct Status {
        std::uint64_t submitted = 0; // newest snapshot handed to the worker
        std::uint64_t persisted = 0; // newest snapshot known to be on the card
        bool busy = false;           // a snapshot is queued or being written
        bool failed = false;         // the most recent attempt failed
        std::string error;           // why it failed
        // Everything submitted is on the card.
        bool clean() const { return !busy && !failed && persisted == submitted; }
    };

    explicit Saver(Storage &storage, std::function<void(const std::string &)> log = {})
        : storage(storage), log(std::move(log)), worker([this] { loop(); }) {}

    ~Saver() {
        {
            std::lock_guard g(lock);
            stopping = true;
        }
        wake.notify_all();
        worker.join(); // finishes a queued snapshot first
    }

    Saver(const Saver &) = delete;
    Saver &operator=(const Saver &) = delete;

    // Start tracking a newly mounted disk whose file already holds image.
    // An empty path means nothing is persisted (read-only or no disk).
    void begin(const std::string &path, const Image &image) {
        std::unique_lock g(lock);
        idle.wait(g, [this] { return !pending && !writing; });
        target = path;
        baseline = image;
        state = Status{};
    }

    // Queue a snapshot for writing; the newest queued snapshot wins. Returns
    // its generation, or 0 if no file is being tracked.
    std::uint64_t submit(const Image &image) {
        std::lock_guard g(lock);
        if (target.empty()) return 0;
        pending = image;
        state.submitted += 1;
        pendingGeneration = state.submitted;
        state.busy = true;
        wake.notify_all();
        return state.submitted;
    }

    // Block until nothing is queued or being written.
    void wait() {
        std::unique_lock g(lock);
        idle.wait(g, [this] { return !pending && !writing; });
    }

    Status status() const {
        std::lock_guard g(lock);
        return state;
    }

    bool tracking() const {
        std::lock_guard g(lock);
        return !target.empty();
    }

private:
    Storage &storage;
    std::function<void(const std::string &)> log;
    mutable std::mutex lock;
    std::condition_variable wake, idle;
    // Guarded by lock. The worker reads target and baseline without the lock
    // only while writing is true, and begin() waits for !writing first.
    std::string target;
    Image baseline;
    std::optional<Image> pending;
    std::uint64_t pendingGeneration = 0;
    bool writing = false, stopping = false;
    Status state;
    std::thread worker; // last: starts after everything above exists

    void loop() {
        std::unique_lock g(lock);
        for (;;) {
            wake.wait(g, [this] { return stopping || pending; });
            if (!pending) return; // stopping with nothing queued
            Image image = std::move(*pending);
            pending.reset();
            auto generation = pendingGeneration;
            writing = true;
            g.unlock();

            std::string error;
            size_t bytes = 0;
            bool ok = write(image, error, bytes);

            g.lock();
            writing = false;
            if (ok) {
                baseline = std::move(image);
                state.persisted = generation;
                state.failed = false;
                state.error.clear();
            } else {
                state.failed = true;
                state.error = error;
            }
            state.busy = pending.has_value();
            auto path = target;
            g.unlock();
            if (log)
                log(ok ? "saved " + std::to_string(bytes / 1024) + " KiB to " + path
                       : "save to " + path + " FAILED: " + error);
            idle.notify_all();
            g.lock();
        }
    }

    bool write(const Image &image, std::string &error, size_t &bytes) {
        if (baseline.size() != image.size() || !storage.matches(target, image.size())) {
            bytes = image.size();
            return storage.replace(target, image, error);
        }
        std::vector<std::pair<size_t, size_t>> ranges;
        for (size_t at = 0; at < image.size(); at += block) {
            size_t n = std::min(block, image.size() - at);
            if (!std::memcmp(&image[at], &baseline[at], n)) continue;
            if (!ranges.empty() && ranges.back().first + ranges.back().second == at)
                ranges.back().second += n; // coalesce neighbours
            else
                ranges.emplace_back(at, n);
            bytes += n;
        }
        if (ranges.empty()) return true;
        return storage.update(target, image, ranges, error);
    }
};

} // namespace pi
