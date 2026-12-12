#include "../../core/battle/battle_math.hpp"
#include "../../core/battle/native_mt19937.hpp"

#include <array>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>

using namespace hills_and_rivers::battle;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

bool testGoldenSequence() {
    const std::array<std::uint32_t, 10> expected{{
        3499211612U, 581869302U, 3890346734U, 3586334585U, 545404204U,
        4161255391U, 3922919429U, 949333985U, 2715962298U, 1323567403U
    }};
    NativeMt19937 native(5489U);
    std::mt19937 standard(5489U);
    for (std::size_t i = 0; i < expected.size(); ++i) {
        if (!expect(native() == expected[i] && standard() == expected[i],
                    "seed 5489 matches canonical MT19937 output")) {
            return false;
        }
    }
    return true;
}

bool testLongSequenceAgainstStandard() {
    NativeMt19937 native(5489U);
    std::mt19937 standard(5489U);
    for (std::size_t i = 0; i < 20000; ++i) {
        if (!expect(native() == standard(),
                    "two-bank native engine matches std::mt19937 across twists")) {
            return false;
        }
    }
    return true;
}

bool testSnapshotRestoreAtBankBoundaries() {
    constexpr std::array<std::size_t, 10> checkpoints{{
        0, 1, 623, 624, 625, 1247, 1248, 1249, 1872, 2496
    }};
    for (const std::size_t checkpoint : checkpoints) {
        NativeMt19937 source(5489U);
        std::mt19937 reference(5489U);
        for (std::size_t i = 0; i < checkpoint; ++i) {
            if (!expect(source() == reference(),
                        "source engines agree before snapshot checkpoint")) {
                return false;
            }
        }

        NativeMt19937 resumed(1U);
        if (!expect(resumed.restore(source.snapshot()),
                    "valid native state snapshot restores")) {
            return false;
        }
        for (std::size_t i = 0; i < 32; ++i) {
            if (!expect(resumed() == reference(),
                        "restored engine continues the exact stream")) {
                return false;
            }
        }
    }
    return true;
}

bool testLittleEndianDumpRoundTripAtBankBoundaries() {
    constexpr std::array<std::size_t, 8> checkpoints{{
        0, 623, 624, 625, 1247, 1248, 1249, 2496
    }};
    for (const std::size_t checkpoint : checkpoints) {
        NativeMt19937 source(5489U);
        std::mt19937 reference(5489U);
        for (std::size_t i = 0; i < checkpoint; ++i) {
            if (!expect(source() == reference(),
                        "raw dump source matches reference before capture")) {
                return false;
            }
        }

        std::array<std::uint8_t, kNativeMt19937SnapshotByteCount> dump{};
        if (!expect(source.writeLittleEndianBytes(dump.data(), dump.size()),
                    "native-size raw state dump exports")) {
            return false;
        }

        NativeMt19937 resumed(1U);
        if (!expect(resumed.restoreFromLittleEndianBytes(dump.data(), dump.size()),
                    "native-size little-endian state dump restores")) {
            return false;
        }
        std::array<std::uint8_t, kNativeMt19937SnapshotByteCount> roundTrip{};
        if (!expect(resumed.writeLittleEndianBytes(roundTrip.data(), roundTrip.size())
                        && roundTrip == dump,
                    "raw byte dump survives import/export exactly")) {
            return false;
        }

        for (std::size_t i = 0; i < 32; ++i) {
            if (!expect(resumed() == reference(),
                        "imported raw dump continues exact MT stream")) {
                return false;
            }
        }
    }
    return true;
}

bool testLittleEndianDumpValidationIsTransactional() {
    NativeMt19937 engine(5489U);
    for (int i = 0; i < 17; ++i) {
        (void)engine();
    }
    const auto before = engine.snapshot();
    std::array<std::uint8_t, kNativeMt19937SnapshotByteCount> dump{};
    if (!expect(!engine.restoreFromLittleEndianBytes(nullptr, dump.size()),
                "null native dump is rejected")) {
        return false;
    }
    if (!expect(!engine.restoreFromLittleEndianBytes(dump.data(), dump.size() - 1),
                "short native dump is rejected")) {
        return false;
    }
    if (!expect(!engine.writeLittleEndianBytes(dump.data(), dump.size() - 1),
                "short output buffer is rejected")) {
        return false;
    }

    dump.fill(0);
    dump[0x1380] = 0xE1; // 1249, invalid absolute cursor.
    dump[0x1381] = 0x04;
    if (!expect(!engine.restoreFromLittleEndianBytes(dump.data(), dump.size()),
                "raw dump cursor above 1248 is rejected")) {
        return false;
    }
    const auto after = engine.snapshot();
    return expect(after.index == before.index && after.words == before.words,
                  "failed raw dump import leaves the previous state untouched");
}

bool testSnapshotIndexValidationIsTransactional() {
    NativeMt19937 engine(5489U);
    for (int i = 0; i < 7; ++i) {
        (void)engine();
    }
    const auto before = engine.snapshot();
    auto invalid = before;
    invalid.index = 1249;
    if (!expect(!engine.restore(invalid),
                "snapshot cursor above 1248 is rejected")) {
        return false;
    }
    const auto after = engine.snapshot();
    return expect(after.index == before.index && after.words == before.words,
                  "failed restore leaves the previous engine state untouched");
}

bool testBattleTrialHelpersAcceptNativeEngine() {
    NativeMt19937 engine(5489U);
    BattleTrialCasualties casualties{};
    if (!expect(tryRollBattleTrials(engine, 5, 40, 60, casualties),
                "native engine is accepted by battle trial helpers")) {
        return false;
    }
    return expect(casualties.side0 == 3 && casualties.side1 == 1,
                  "native engine preserves the known two-loop battle fixture")
        && expect(nativeRandomValue(engine, 100) == 2,
                  "ten battle draws advance the native engine exactly ten outputs");
}

bool testReseedingAfterUseRegeneratesTheActiveBank() {
    NativeMt19937 reused(5489U);
    for (int i = 0; i < 700; ++i) {
        (void)reused();
    }
    reused.seedWith(5489U);

    std::mt19937 fresh(5489U);
    for (int i = 0; i < 100; ++i) {
        if (!expect(reused() == fresh(),
                    "reseed after use restarts the stream despite stale inactive-bank data")) {
            return false;
        }
    }
    return true;
}

} // namespace

int main() {
    const bool passed =
        testGoldenSequence()
        && testLongSequenceAgainstStandard()
        && testSnapshotRestoreAtBankBoundaries()
        && testLittleEndianDumpRoundTripAtBankBoundaries()
        && testLittleEndianDumpValidationIsTransactional()
        && testSnapshotIndexValidationIsTransactional()
        && testBattleTrialHelpersAcceptNativeEngine()
        && testReseedingAfterUseRegeneratesTheActiveBank();
    if (!passed) return 1;
    std::cout << "[PASS] 8 native MT19937 tests\n";
    return 0;
}
