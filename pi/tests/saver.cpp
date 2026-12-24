// Host test for FM-16 OS disk persistence (pi/src/saver.hpp) with simulated
// SD card failures. Runs under ctest as pi_saver; build it with
// -fsanitize=thread to check the worker/emulator handoff for data races:
//   c++ -std=c++20 -g -fsanitize=thread -Ipi/src pi/tests/saver.cpp -o build-pi/saver_tsan && build-pi/saver_tsan
#include "saver.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>

using namespace pi;

#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #x);                   \
            std::exit(1);                                                                          \
        }                                                                                          \
    } while (0)

// An in-memory card. Failures can strike before any byte is written, after
// part of the data is written (a torn save), or at fsync.
class FakeCard final : public Storage {
public:
    enum class Fault { None, Open, Torn, Fsync };
    std::mutex lock;
    std::map<std::string, Image> files;
    std::atomic<int> failures{0}; // how many upcoming writes fail
    Fault fault = Fault::Torn;
    std::atomic<int> updates{0}, replaces{0};
    std::atomic<int> delayMs{0};
    size_t lastBytes = 0;

    bool update(const std::string &path, const Image &image,
                const std::vector<std::pair<size_t, size_t>> &ranges, std::string &error) override {
        ++updates;
        pause();
        std::lock_guard g(lock);
        auto &file = files.at(path);
        CHECK(file.size() == image.size());
        bool failing = take();
        if (failing && fault == Fault::Open) {
            error = "open: Input/output error";
            return false;
        }
        lastBytes = 0;
        for (size_t i = 0; i < ranges.size(); ++i) {
            if (failing && fault == Fault::Torn && i == ranges.size() / 2) {
                // Half the first torn range lands, the rest never does.
                auto [at, size] = ranges[i];
                std::copy_n(&image[at], size / 2, &file[at]);
                error = "write: Input/output error";
                return false;
            }
            auto [at, size] = ranges[i];
            std::copy_n(&image[at], size, &file[at]);
            lastBytes += size;
        }
        if (failing) {
            error = "fsync: Input/output error";
            return false;
        }
        return true;
    }

    bool replace(const std::string &path, const Image &image, std::string &error) override {
        ++replaces;
        pause();
        std::lock_guard g(lock);
        if (take()) {
            error = "replace: No space left on device";
            return false; // publish() leaves the old file alone on failure
        }
        files[path] = image;
        return true;
    }

    bool matches(const std::string &path, size_t size) override {
        std::lock_guard g(lock);
        auto it = files.find(path);
        return it != files.end() && it->second.size() == size;
    }

    Image read(const std::string &path) {
        std::lock_guard g(lock);
        return files.at(path);
    }

private:
    bool take() {
        int n = failures.load();
        while (n > 0 && !failures.compare_exchange_weak(n, n - 1)) {
        }
        return n > 0;
    }
    void pause() {
        if (int ms = delayMs.load()) std::this_thread::sleep_for(std::chrono::milliseconds(ms));
    }
};

constexpr size_t diskSize = 1 << 20;
const std::string path = "/boot/FM16/Saves/Game.f32";

Image pattern(std::uint8_t seed) {
    Image image(diskSize);
    for (size_t i = 0; i < image.size(); ++i) image[i] = std::uint8_t(i * 31 + seed);
    return image;
}

// Scribble over a few separated blocks, as a guest save would.
void scribble(Image &image, std::uint8_t value) {
    for (size_t at : {size_t(0), size_t(5 * 4096 + 17), size_t(40 * 4096), size_t(200 * 4096 + 4095)})
        image[at] = value;
}

// Mirrors App::flush(true): resubmit after a failure, report clean only when
// everything submitted is on the card.
bool flushAndWait(Saver &saver, const Image &image, bool &dirty) {
    if (dirty || saver.status().failed) {
        saver.submit(image);
        dirty = false;
    }
    saver.wait();
    return saver.status().clean();
}

void successfulSaveWritesOnlyChangedBlocks() {
    FakeCard card;
    auto disk = pattern(1);
    card.files[path] = disk;
    Saver saver(card);
    saver.begin(path, disk);
    scribble(disk, 0xee);
    bool dirty = true;
    CHECK(flushAndWait(saver, disk, dirty));
    CHECK(card.read(path) == disk);
    CHECK(card.lastBytes == 4 * Saver::block);
    auto st = saver.status();
    CHECK(st.persisted == st.submitted && st.submitted == 1 && !st.failed && !st.busy);
}

void failedSaveIsReportedRetainedAndRetried(FakeCard::Fault fault) {
    FakeCard card;
    card.fault = fault;
    auto disk = pattern(2);
    card.files[path] = disk;
    Saver saver(card);
    saver.begin(path, disk);
    scribble(disk, 0x5a);
    bool dirty = true;

    card.failures = 1;
    CHECK(!flushAndWait(saver, disk, dirty)); // never claims success after a failed write
    auto st = saver.status();
    CHECK(st.failed && !st.busy && st.persisted == 0 && st.submitted == 1);
    CHECK(!st.error.empty());
    // A failed fsync may still have reached the card; the others did not.
    if (fault != FakeCard::Fault::Fsync) CHECK(card.read(path) != disk);

    // The guest is untouched and keeps writing meanwhile.
    scribble(disk, 0x77);
    dirty = true;

    // Waiting again without a resubmission must not report success either.
    saver.wait();
    CHECK(!saver.status().clean());

    // A retry rewrites every block changed since the last good save,
    // including any the failed attempt left half written.
    CHECK(flushAndWait(saver, disk, dirty));
    CHECK(card.read(path) == disk);
    st = saver.status();
    CHECK(!st.failed && st.error.empty() && st.persisted == st.submitted && st.submitted == 2);

    // Failure is sticky across a clean guest: a failed save with no new
    // guest writes is still retried by the next flush.
    card.failures = 1;
    scribble(disk, 0x99);
    dirty = true;
    CHECK(!flushAndWait(saver, disk, dirty));
    CHECK(!dirty);
    CHECK(flushAndWait(saver, disk, dirty));
    CHECK(card.read(path) == disk);
}

void repeatedFailuresThenRecovery() {
    FakeCard card;
    auto disk = pattern(3);
    card.files[path] = disk;
    Saver saver(card);
    saver.begin(path, disk);
    scribble(disk, 1);
    bool dirty = true;
    card.failures = 5;
    for (int i = 0; i < 5; ++i) CHECK(!flushAndWait(saver, disk, dirty));
    CHECK(flushAndWait(saver, disk, dirty));
    CHECK(card.read(path) == disk);
}

void missingFileIsRecreated() {
    FakeCard card;
    auto disk = pattern(4);
    Saver saver(card);
    saver.begin(path, disk); // file vanished from the card meanwhile
    scribble(disk, 2);
    bool dirty = true;
    card.failures = 1;
    CHECK(!flushAndWait(saver, disk, dirty));
    CHECK(!card.matches(path, diskSize));
    CHECK(flushAndWait(saver, disk, dirty));
    CHECK(card.read(path) == disk && card.replaces == 2);
}

void newestSnapshotWinsUnderLoad() {
    FakeCard card;
    card.delayMs = 2;
    auto disk = pattern(5);
    card.files[path] = disk;
    Saver saver(card);
    saver.begin(path, disk);
    // The emulator submits much faster than the card writes, polling status
    // all the while, as the run loop does every frame.
    for (int i = 0; i < 200; ++i) {
        disk[size_t(i) * 4096 % diskSize] = std::uint8_t(i);
        saver.submit(disk);
        auto st = saver.status();
        CHECK(st.persisted <= st.submitted);
    }
    saver.wait();
    auto st = saver.status();
    CHECK(st.clean() && st.submitted == 200 && st.persisted == 200);
    CHECK(card.read(path) == disk);
    CHECK(card.updates < 200); // intermediate snapshots were superseded
}

void failureWhileSnapshotsQueue() {
    FakeCard card;
    card.delayMs = 50;
    auto disk = pattern(6);
    card.files[path] = disk;
    Saver saver(card);
    saver.begin(path, disk);
    card.failures = 1;
    scribble(disk, 3);
    saver.submit(disk); // this one fails
    while (card.updates == 0) std::this_thread::yield(); // the worker has taken it
    scribble(disk, 4);
    saver.submit(disk); // queued behind it; succeeds
    saver.wait();
    auto st = saver.status();
    CHECK(st.clean() && st.persisted == 2);
    CHECK(card.read(path) == disk);
}

void beginWaitsAndResets() {
    FakeCard card;
    card.delayMs = 20;
    auto a = pattern(7), b = pattern(8);
    const std::string other = "/boot/FM16/Saves/Other.f32";
    card.files[path] = a;
    card.files[other] = b;
    Saver saver(card);
    saver.begin(path, a);
    card.failures = 1;
    scribble(a, 5);
    saver.submit(a);
    saver.begin(other, b); // waits for the in-flight write; status starts fresh
    auto st = saver.status();
    CHECK(!st.failed && st.submitted == 0 && st.persisted == 0 && !st.busy);
    saver.begin("", {});
    CHECK(saver.submit(a) == 0 && !saver.tracking());
}

void destructorFinishesQueuedSave() {
    FakeCard card;
    card.delayMs = 10;
    auto disk = pattern(9);
    card.files[path] = disk;
    {
        Saver saver(card);
        saver.begin(path, disk);
        scribble(disk, 6);
        saver.submit(disk);
    }
    CHECK(card.read(path) == disk);
}

int main() {
    successfulSaveWritesOnlyChangedBlocks();
    failedSaveIsReportedRetainedAndRetried(FakeCard::Fault::Torn);
    failedSaveIsReportedRetainedAndRetried(FakeCard::Fault::Open);
    failedSaveIsReportedRetainedAndRetried(FakeCard::Fault::Fsync);
    repeatedFailuresThenRecovery();
    missingFileIsRecreated();
    newestSnapshotWinsUnderLoad();
    failureWhileSnapshotsQueue();
    beginWaitsAndResets();
    destructorFinishesQueuedSave();
    std::puts("saver: all checks passed");
}
