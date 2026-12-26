#pragma once

#if !defined(LILYSHARK_DEVICE)

#include "../platform.h"

namespace {

/// Put real frames through the real capture writer into a real file.
///
/// Before this, nothing anywhere ran that path end to end. The encoder had
/// byte-exact unit tests against an in-memory sink, the T-Deck sink had tests
/// against a fake SD card, scripts/lscap.py had tests against a golden record
/// pasted in from the encoder -- and no test took a frame from the generator,
/// wrote it to a filesystem, and read the file back. So the numbering, the
/// directory creation, the flush and the byte stream had never been checked
/// against each other, on any machine, and the deck's card slot was the only
/// place they would ever have met.
///
/// The gate runs this into a temp directory and then runs
/// `scripts/lscap.py validate` over what it produced, which is also the first
/// time the C++ writer and the Python reader have been compared on bytes
/// neither of them was handed.
///
/// The frames are synthetic and say so: SimulateSource marks every frame
/// FrameOrigin::Synthetic, the record carries the synthetic metadata bit, and
/// the reader reports it. A capture produced by this mode can never be
/// mistaken for one produced by a radio.
bool run_simulator_capture_test(const char *directory)
{
    constexpr unsigned kCaptureTestFrames = 24U;
    const RadioProfile &profile = builtinProfiles()[0];
    lilyshark::device::SimulateSource source{};

    for(unsigned pass = 1; pass <= 2U; ++pass) {
        lilyshark::PosixCaptureSink sink{};
        LilysharkCaptureWriter writer{sink};
        char path[512]{};
        if(!sink.openNextCapture(directory, path, sizeof(path), kLilysharkCaptureExtension)) {
            std::fprintf(stderr, "Lilyshark capture test could not open a file: %s\n",
                         captureStorageStatusSentence(sink.status()));
            return false;
        }
        // Two passes because the numbering is what stops a second session
        // overwriting the first one on a card, and a sink that reopened
        // capture-0001 would lose the earlier capture without a word.
        char expected[512]{};
        std::snprintf(expected, sizeof(expected), "%s/lilyshark/capture-%04u%s", directory, pass,
                      kLilysharkCaptureExtension);
        if(std::strcmp(path, expected) != 0) {
            std::fprintf(stderr, "Lilyshark capture test expected %s and opened %s\n", expected,
                         path);
            return false;
        }
        if(writer.begin() != LilysharkCaptureWriteResult::Ok) {
            std::fprintf(stderr, "Lilyshark capture test could not write the file header: %s\n",
                         captureStorageStatusSentence(sink.status()));
            return false;
        }
        for(unsigned index = 0; index < kCaptureTestFrames; ++index) {
            const RawFrame frame = source.next(index * lilyshark::device::kSimulateFrameIntervalMs,
                                               profile.center_frequency_hz, profile.bandwidth_hz,
                                               profile.spreading_factor,
                                               profile.coding_rate_denominator, profile.id,
                                               profile.protocol_hint);
            if(writer.write(frame) != LilysharkCaptureWriteResult::Ok) {
                std::fprintf(stderr, "Lilyshark capture test failed on frame %u: %s\n", index,
                             captureStorageStatusSentence(sink.status()));
                return false;
            }
        }
        if(!sink.flush()) {
            std::fprintf(stderr, "Lilyshark capture test could not flush: %s\n",
                         captureStorageStatusSentence(sink.status()));
            return false;
        }
        sink.close();
        std::printf("Lilyshark capture test wrote %u frames: %s\n", kCaptureTestFrames, path);
    }

    // A refused directory must arrive as a refused directory. This is the one
    // storage fault an ordinary filesystem can be made to produce on demand,
    // and it proves the status is carried out of the sink rather than
    // flattened into "unavailable" on the way.
    char blocker[512]{};
    std::snprintf(blocker, sizeof(blocker), "%s/blocked", directory);
    std::FILE *occupied = std::fopen(blocker, "wb");
    if(occupied == nullptr) {
        std::fprintf(stderr, "Lilyshark capture test could not stage a blocked directory\n");
        return false;
    }
    std::fclose(occupied);
    lilyshark::PosixCaptureSink blocked_sink{};
    char blocked_path[512]{};
    if(blocked_sink.openNextCapture(blocker, blocked_path, sizeof(blocked_path),
                                    kLilysharkCaptureExtension) ||
       blocked_sink.status() != CaptureStorageStatus::DirectoryRefused) {
        std::fprintf(stderr, "Lilyshark capture test misreported a refused directory as: %s\n",
                     captureStorageStatusSentence(blocked_sink.status()));
        return false;
    }

    std::printf("Lilyshark simulator capture test passed\n");
    return true;
}

} // namespace

#endif // !LILYSHARK_DEVICE
