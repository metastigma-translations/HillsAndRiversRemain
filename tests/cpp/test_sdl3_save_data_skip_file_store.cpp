#include "../../platform/sdl3/save_data_skip_file_store.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

using namespace hills_and_rivers;

namespace {

bool expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "[FAIL] " << message << '\n';
        return false;
    }
    return true;
}

std::filesystem::path testRoot() {
    return std::filesystem::temp_directory_path()
        / "hnr-sdl3-save-data-skip-store-test";
}

bool testMissingPreferenceUsesNativeDefaultSnapshot() {
    const auto root = testRoot();
    std::error_code error{};
    std::filesystem::remove_all(root, error);

    platform::sdl3::Sdl3SaveDataSkipServices services(root);
    const auto status = services.load();
    const auto& snapshot = services.persistenceHost().snapshot();
    const bool success =
        status == script::SaveDataSkipLoadStatus::defaults_used
        && snapshot.introductionMarkers ==
            game::SaveDataSkipSnapshot::IntroductionMarkers{}
        && snapshot.group2Words ==
            game::SaveDataSkipSnapshot::Group2Words{};
    std::filesystem::remove_all(root, error);
    return expect(success,
                  "missing direct_flag.dat loads constructor-zeroed native fields");
}

bool testSdl3FileStorePersistsOneSharedBlobAcrossServiceInstances() {
    const auto root = testRoot();
    std::error_code error{};
    std::filesystem::remove_all(root, error);

    bool success = false;
    {
        platform::sdl3::Sdl3SaveDataSkipServices services(root);
        if (services.load() != script::SaveDataSkipLoadStatus::defaults_used) {
            return expect(false, "first service begins from absent preference");
        }

        auto words = game::SaveDataSkipSnapshot::Group2Words{{
            0x80000001u, 2u, 3u, 4u, 5u, 6u, 7u, 8u,
            9u, 10u, 11u, 12u, 13u, 14u, 15u, 0xFEDCBA98u
        }};
        if (!services.persistenceHost().saveSkipGroup2Words(words) ||
            !services.persistenceHost().markIntroductionSkip(17u)) {
            return expect(false, "service writes both EventFlag and Introduction changes");
        }
    }

    {
        platform::sdl3::Sdl3SaveDataSkipServices reloaded(root);
        if (reloaded.load() != script::SaveDataSkipLoadStatus::loaded) {
            return expect(false, "second service reads the persisted blob");
        }
        const auto& snapshot = reloaded.persistenceHost().snapshot();
        success = snapshot.introductionMarkers[17]
            && snapshot.group2Words[0] == 0x80000001u
            && snapshot.group2Words[15] == 0xFEDCBA98u;
    }

    const auto file = root / game::kSaveDataSkipPreferenceKey;
    success = success && std::filesystem::exists(file)
        && std::filesystem::file_size(file, error) == 232u
        && !error;
    std::filesystem::remove_all(root, error);
    return expect(success,
                  "SDL3 preference store persists one 232-byte shared payload across instances");
}

bool testFileStoreRejectsUnknownKeysAndWrongPayloadSize() {
    const auto root = testRoot();
    std::error_code error{};
    std::filesystem::remove_all(root, error);
    platform::sdl3::Sdl3SaveDataSkipFileStore store(root);
    std::array<std::uint8_t, 232> bytes{};
    const bool wrongKeyRead =
        store.readBlob("another_key").status ==
            script::SaveDataSkipBlobReadStatus::failure;
    const bool wrongKeyWrite = !store.writeAndSynchronize(
        "another_key", bytes.data(), bytes.size());
    const bool wrongSizeWrite = !store.writeAndSynchronize(
        game::kSaveDataSkipPreferenceKey, bytes.data(), bytes.size() - 1u);
    std::filesystem::remove_all(root, error);
    return expect(wrongKeyRead && wrongKeyWrite && wrongSizeWrite,
                  "only the native direct_flag.dat key and exact 232-byte payload are accepted");
}

bool testMalformedExistingBlobIsReportedWithoutOverread() {
    const auto root = testRoot();
    std::error_code error{};
    std::filesystem::remove_all(root, error);
    std::filesystem::create_directories(root, error);
    {
        std::ofstream output(
            root / game::kSaveDataSkipPreferenceKey,
            std::ios::binary | std::ios::trunc);
        const std::array<std::uint8_t, 17> shortBytes{};
        output.write(reinterpret_cast<const char*>(shortBytes.data()),
                     static_cast<std::streamsize>(shortBytes.size()));
    }

    platform::sdl3::Sdl3SaveDataSkipServices services(root);
    const auto status = services.load();
    std::filesystem::remove_all(root, error);
    return expect(status == script::SaveDataSkipLoadStatus::malformed_blob,
                  "short on-disk preference is rejected by the safe portable decoder");
}

} // namespace

int main() {
    const bool passed =
        testMissingPreferenceUsesNativeDefaultSnapshot()
        && testSdl3FileStorePersistsOneSharedBlobAcrossServiceInstances()
        && testFileStoreRejectsUnknownKeysAndWrongPayloadSize()
        && testMalformedExistingBlobIsReportedWithoutOverread();
    if (!passed) return 1;
    std::cout << "[PASS] 4 SDL3 SaveData Skip file-store test groups\n";
}
