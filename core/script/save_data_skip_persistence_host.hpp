#pragma once

// Persistence adapter for the shared native SaveData::Skip object. The
// underlying store is injected: this header does not depend on Foundation,
// NSUserDefaults, SDL3 or a renderer.

#include "../game/save_data_skip_snapshot.hpp"
#include "script_event_flag_command.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace hills_and_rivers::script {

enum class SaveDataSkipBlobReadStatus {
    found,
    not_found,
    failure
};

struct SaveDataSkipBlobReadResult {
    SaveDataSkipBlobReadStatus status{SaveDataSkipBlobReadStatus::failure};
    std::vector<std::uint8_t> bytes{};
};

// A platform implementation should read/write the named preference value.
// writeAndSynchronize() must not report success until the value is stored and
// the platform's equivalent of NSUserDefaults::synchronize has completed.
class SaveDataSkipBlobStore {
public:
    virtual ~SaveDataSkipBlobStore() = default;

    [[nodiscard]] virtual SaveDataSkipBlobReadResult readBlob(
        const char* key) = 0;

    [[nodiscard]] virtual bool writeAndSynchronize(
        const char* key,
        const std::uint8_t* bytes,
        std::size_t byteCount) = 0;
};

enum class SaveDataSkipLoadStatus {
    loaded,
    defaults_used,
    storage_failure,
    malformed_blob
};

// Implements the existing Script EventFlag group-2 persistence callback and
// exposes the companion Introduction marker API over the same 232-byte blob.
// The store remains abstract; an application host owns the concrete platform
// implementation and calls load() during startup before EventCtrl runs.
class SaveDataSkipPersistenceHost final
    : public ScriptEventFlagPersistenceHost {
public:
    explicit SaveDataSkipPersistenceHost(SaveDataSkipBlobStore& store) noexcept
        : store_(store) {}

    [[nodiscard]] SaveDataSkipLoadStatus load() {
        const SaveDataSkipBlobReadResult loaded =
            store_.readBlob(game::kSaveDataSkipPreferenceKey);
        switch (loaded.status) {
        case SaveDataSkipBlobReadStatus::not_found:
            state_ = game::SaveDataSkipSnapshot{};
            return SaveDataSkipLoadStatus::defaults_used;
        case SaveDataSkipBlobReadStatus::failure:
            return SaveDataSkipLoadStatus::storage_failure;
        case SaveDataSkipBlobReadStatus::found:
            break;
        }

        const auto decoded = game::SaveDataSkipSnapshot::decodeLittleEndianBytes(
            loaded.bytes.data(), loaded.bytes.size());
        if (!decoded.has_value()) {
            return SaveDataSkipLoadStatus::malformed_blob;
        }
        state_ = *decoded;
        return SaveDataSkipLoadStatus::loaded;
    }

    [[nodiscard]] bool saveSkipGroup2Words(
        const std::array<std::uint32_t, 16>& words) override {
        game::SaveDataSkipSnapshot staged = state_;
        staged.setGroup2Words(words);
        if (!persist(staged)) return false;
        state_ = std::move(staged);
        return true;
    }

    // Mirrors IntroductionText::saveSkipData(): an already-set marker does
    // not write again; otherwise the marker and all group-2 words are saved
    // together in the same direct_flag.dat blob.
    [[nodiscard]] bool markIntroductionSkip(std::size_t index) {
        game::SaveDataSkipSnapshot staged = state_;
        if (!staged.setIntroductionSkipMarker(index, true)) return false;
        if (state_.introductionMarkers[index]) return true;
        if (!persist(staged)) return false;
        state_ = std::move(staged);
        return true;
    }

    [[nodiscard]] const game::SaveDataSkipSnapshot& snapshot() const noexcept {
        return state_;
    }

private:
    [[nodiscard]] bool persist(
        const game::SaveDataSkipSnapshot& staged) {
        const auto bytes = staged.encodeLittleEndianBytes();
        return store_.writeAndSynchronize(
            game::kSaveDataSkipPreferenceKey,
            bytes.data(),
            bytes.size());
    }

    SaveDataSkipBlobStore& store_;
    game::SaveDataSkipSnapshot state_{};
};

} // namespace hills_and_rivers::script
