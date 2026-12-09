#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::events {

// Native Script::EventFlag uses three numeric groups, not faction identifiers.
inline constexpr std::array<std::size_t, 3> kEventFlagWordCounts{{8, 1, 16}};
inline constexpr std::array<std::size_t, 3> kEventFlagBitCounts{{256, 32, 512}};

struct EventFlagState {
    std::array<std::uint32_t, 8> group0{};
    std::array<std::uint32_t, 1> group1{};
    std::array<std::uint32_t, 16> group2{};
};

enum class EventFlagOperation : std::int32_t {
    clear = 0,
    set = 1,
    toggle = 2,
    check = 3,
};

struct EventFlagResult {
    bool validAddress{false};
    bool recognizedOperation{false};
    bool mutationApplied{false};
    bool stateChanged{false};
    std::int32_t nativeReturnValue{0};
    // Native EventFlag copies group 2 to SaveData::Skip and calls save()
    // whenever group==2 and operation!=3, including unsupported operations.
    bool requiresSkipSave{false};
};

[[nodiscard]] inline std::uint32_t* eventFlagWord(
    EventFlagState& state,
    std::int32_t group,
    std::size_t wordIndex) noexcept
{
    switch (group) {
    case 0:
        return wordIndex < state.group0.size() ? &state.group0[wordIndex] : nullptr;
    case 1:
        return wordIndex < state.group1.size() ? &state.group1[wordIndex] : nullptr;
    case 2:
        return wordIndex < state.group2.size() ? &state.group2[wordIndex] : nullptr;
    default:
        return nullptr;
    }
}

[[nodiscard]] inline EventFlagResult executeEventFlag(
    EventFlagState& state,
    std::int32_t group,
    std::int32_t bitIndex,
    std::int32_t operation) noexcept
{
    EventFlagResult result{};
    if (group < 0 || group >= static_cast<std::int32_t>(kEventFlagBitCounts.size()) ||
        bitIndex < 0 ||
        bitIndex >= static_cast<std::int32_t>(kEventFlagBitCounts[static_cast<std::size_t>(group)])) {
        return result;
    }

    const std::size_t index = static_cast<std::size_t>(bitIndex);
    const std::size_t wordIndex = index / 32u;
    const unsigned bitOffset = static_cast<unsigned>(index % 32u);
    const std::uint32_t mask = std::uint32_t{1} << bitOffset;
    std::uint32_t* word = eventFlagWord(state, group, wordIndex);
    if (word == nullptr) return result;

    result.validAddress = true;
    result.requiresSkipSave = group == 2 &&
        operation != static_cast<std::int32_t>(EventFlagOperation::check);

    const bool wasSet = (*word & mask) != 0;
    switch (static_cast<EventFlagOperation>(operation)) {
    case EventFlagOperation::clear:
        *word &= ~mask;
        result.recognizedOperation = true;
        result.mutationApplied = true;
        break;
    case EventFlagOperation::set:
        *word |= mask;
        result.recognizedOperation = true;
        result.mutationApplied = true;
        break;
    case EventFlagOperation::toggle:
        *word ^= mask;
        result.recognizedOperation = true;
        result.mutationApplied = true;
        break;
    case EventFlagOperation::check:
        result.recognizedOperation = true;
        result.nativeReturnValue = wasSet ? 1 : 0;
        break;
    default:
        // Native dispatch applies no helper; group 2 still reaches its
        // non-check persistence tail for any operation value other than 3.
        break;
    }

    result.stateChanged = wasSet != ((*word & mask) != 0);
    return result;
}

} // namespace hills_and_rivers::events
