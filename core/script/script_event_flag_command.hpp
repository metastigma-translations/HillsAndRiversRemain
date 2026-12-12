#pragma once

// Portable Script::flagScript(opcode 4) command adapter. Numeric storage and
// operation semantics come from the shared native EventFlag projection.

#include "script_event_runtime.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace hills_and_rivers::script {

enum class ScriptEventFlagCommandError {
    none,
    wrong_opcode,
    flag_host_unavailable,
    command_too_short,
    script_command_cursor_unavailable,
    script_command_cursor_mismatch,
    script_command_cursor_overflow,
    group_two_persistence_host_missing,
    group_two_persistence_failed,
};

// EventFlag(group 2, operation != 3) copies all sixteen native words into
// SaveData::Skip +0x28 and calls SaveData::Skip::save(). The platform/save
// adapter must report success only after both operations have completed.
class ScriptEventFlagPersistenceHost {
public:
    virtual ~ScriptEventFlagPersistenceHost() = default;

    [[nodiscard]] virtual bool saveSkipGroup2Words(
        const std::array<std::uint32_t, 16>& words) = 0;
};

class ScriptEventFlagCommandHost final : public ScriptCommandExecutionHost {
public:
    explicit ScriptEventFlagCommandHost(
        ScriptEventFlagPersistenceHost* persistenceHost = nullptr) noexcept
        : persistenceHost_(persistenceHost) {}

    [[nodiscard]] ScriptEventFlagCommandError lastError() const noexcept {
        return lastError_;
    }

    [[nodiscard]] const events::EventFlagResult& lastFlagResult() const noexcept {
        return lastFlagResult_;
    }

    [[nodiscard]] std::int32_t lastGroup() const noexcept {
        return lastGroup_;
    }

    [[nodiscard]] std::int32_t lastBitIndex() const noexcept {
        return lastBitIndex_;
    }

    [[nodiscard]] std::int32_t lastOperation() const noexcept {
        return lastOperation_;
    }

    [[nodiscard]] std::optional<std::int32_t> executeCommand(
        std::int32_t,
        std::int32_t commandIndex,
        std::uint8_t opcode,
        const std::vector<std::uint8_t>& nativeCommandBytes,
        ScriptEventRuntimeSnapshot& snapshot) override {
        lastError_ = ScriptEventFlagCommandError::none;
        lastFlagResult_ = {};
        if (opcode != 4u || nativeCommandBytes.empty() ||
            nativeCommandBytes[0] != 4u) {
            lastError_ = ScriptEventFlagCommandError::wrong_opcode;
            return std::nullopt;
        }
        // Native flagScript reads group at +1, signed BE16 bit index at
        // +2..+3, and operation at +4 from its five-byte std::string.
        if (nativeCommandBytes.size() < 5u) {
            lastError_ = ScriptEventFlagCommandError::command_too_short;
            return std::nullopt;
        }
        if (!snapshot.queue.commandCursor.has_value()) {
            lastError_ =
                ScriptEventFlagCommandError::script_command_cursor_unavailable;
            return std::nullopt;
        }
        if (*snapshot.queue.commandCursor != commandIndex) {
            lastError_ =
                ScriptEventFlagCommandError::script_command_cursor_mismatch;
            return std::nullopt;
        }
        if (commandIndex == std::numeric_limits<std::int32_t>::max()) {
            lastError_ =
                ScriptEventFlagCommandError::script_command_cursor_overflow;
            return std::nullopt;
        }

        lastGroup_ = readSignedByte(nativeCommandBytes[1]);
        lastBitIndex_ = readSignedBigEndian16(
            nativeCommandBytes[2], nativeCommandBytes[3]);
        lastOperation_ = readSignedByte(nativeCommandBytes[4]);

        // Stage the Script-owned state. A required persistence operation must
        // succeed before the new flag words become visible in the snapshot.
        events::EventFlagState staged = snapshot.eventFlags;
        lastFlagResult_ = events::executeEventFlag(
            staged, lastGroup_, lastBitIndex_, lastOperation_);
        if (!lastFlagResult_.validAddress) {
            // Native EventFlag returns zero for an invalid group/bit address;
            // flagScript ignores that return and completes synchronously.
            return 0;
        }

        if (lastFlagResult_.requiresSkipSave) {
            if (persistenceHost_ == nullptr) {
                lastError_ =
                    ScriptEventFlagCommandError::group_two_persistence_host_missing;
                return std::nullopt;
            }
            if (!persistenceHost_->saveSkipGroup2Words(staged.group2)) {
                lastError_ =
                    ScriptEventFlagCommandError::group_two_persistence_failed;
                return std::nullopt;
            }
        }

        snapshot.eventFlags = staged;
        return 0;
    }

private:
    [[nodiscard]] static std::int32_t readSignedByte(
        std::uint8_t value) noexcept {
        return value < 0x80u
            ? static_cast<std::int32_t>(value)
            : static_cast<std::int32_t>(value) - 0x100;
    }

    [[nodiscard]] static std::int32_t readSignedBigEndian16(
        std::uint8_t high,
        std::uint8_t low) noexcept {
        const std::uint16_t bits = static_cast<std::uint16_t>(
            (static_cast<std::uint16_t>(high) << 8u) |
            static_cast<std::uint16_t>(low));
        return bits < 0x8000u
            ? static_cast<std::int32_t>(bits)
            : static_cast<std::int32_t>(bits) - 0x10000;
    }

    ScriptEventFlagPersistenceHost* persistenceHost_{nullptr};
    ScriptEventFlagCommandError lastError_{ScriptEventFlagCommandError::none};
    events::EventFlagResult lastFlagResult_{};
    std::int32_t lastGroup_{0};
    std::int32_t lastBitIndex_{0};
    std::int32_t lastOperation_{0};
};

} // namespace hills_and_rivers::script
