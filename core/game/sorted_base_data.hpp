#pragma once

#include "base_runtime_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace hills_and_rivers::game {

struct SortedBaseDataRecord {
    std::int32_t ownerStateIndex{-1};
    std::int32_t baseIndex{-1};
};

static_assert(sizeof(SortedBaseDataRecord) == 8,
              "native BackupBaseData records are exactly two 32-bit words");

enum class SortedBaseDataUpdateStatus {
    success,
    invalid_base_record
};

namespace sorted_base_data_detail {

inline constexpr std::size_t kInsertionSortThreshold = 16;

constexpr void swapWholeRecord(
    SortedBaseDataRecord& left,
    SortedBaseDataRecord& right) noexcept {
    const SortedBaseDataRecord temporary = left;
    left = right;
    right = temporary;
}

[[nodiscard]] inline std::int32_t medianOwner(
    std::int32_t first,
    std::int32_t middle,
    std::int32_t last) noexcept {
    if (first < middle) {
        if (middle < last) return middle;
        if (first < last) return last;
        return first;
    }
    if (first < last) return first;
    if (middle < last) return last;
    return middle;
}

template <typename RecordArray>
[[nodiscard]] inline std::size_t unguardedPartition(
    RecordArray& records,
    std::size_t first,
    std::size_t last,
    std::int32_t pivotOwner) noexcept {
    std::size_t left = first;
    std::size_t right = last;
    for (;;) {
        while (records[left].ownerStateIndex < pivotOwner) ++left;
        --right;
        while (records[right].ownerStateIndex > pivotOwner) --right;
        if (left >= right) return left;
        swapWholeRecord(records[left], records[right]);
        ++left;
    }
}

template <typename RecordArray>
inline void unguardedLinearInsert(
    RecordArray& records,
    std::size_t position,
    const SortedBaseDataRecord& value) noexcept {
    std::size_t hole = position;
    while (records[hole - 1].ownerStateIndex > value.ownerStateIndex) {
        records[hole] = records[hole - 1];
        --hole;
    }
    records[hole] = value;
}

template <typename RecordArray>
inline void insertionSort(
    RecordArray& records,
    std::size_t first,
    std::size_t last) noexcept {
    if (first == last) return;
    for (std::size_t position = first + 1; position < last; ++position) {
        const SortedBaseDataRecord value = records[position];
        if (value.ownerStateIndex < records[first].ownerStateIndex) {
            for (std::size_t hole = position; hole > first; --hole) {
                records[hole] = records[hole - 1];
            }
            records[first] = value;
        } else {
            unguardedLinearInsert(records, position, value);
        }
    }
}

template <typename RecordArray>
inline void unguardedInsertionSort(
    RecordArray& records,
    std::size_t first,
    std::size_t last) noexcept {
    for (std::size_t position = first; position < last; ++position) {
        const SortedBaseDataRecord value = records[position];
        unguardedLinearInsert(records, position, value);
    }
}

template <typename RecordArray>
inline void finalInsertionSort(
    RecordArray& records,
    std::size_t first,
    std::size_t last) noexcept {
    if (last - first > kInsertionSortThreshold) {
        const std::size_t middle = first + kInsertionSortThreshold;
        insertionSort(records, first, middle);
        unguardedInsertionSort(records, middle, last);
    } else {
        insertionSort(records, first, last);
    }
}

template <typename RecordArray>
inline void pushHeap(
    RecordArray& records,
    std::size_t first,
    std::size_t hole,
    std::size_t top,
    const SortedBaseDataRecord& value) noexcept {
    while (hole > top) {
        const std::size_t parent = (hole - 1) / 2;
        if (records[first + parent].ownerStateIndex <
            value.ownerStateIndex) {
            records[first + hole] = records[first + parent];
            hole = parent;
        } else {
            break;
        }
    }
    records[first + hole] = value;
}

// secondChild is the zero-based right-child index. Native ARM code chooses
// the right child on equal keys and handles the sole-left-child case at
// secondChild == length.
template <typename RecordArray>
inline void adjustHeap(
    RecordArray& records,
    std::size_t first,
    std::size_t hole,
    std::size_t length,
    const SortedBaseDataRecord& value) noexcept {
    const std::size_t top = hole;
    std::size_t secondChild = 2 * (hole + 1);
    while (secondChild < length) {
        if (records[first + secondChild].ownerStateIndex <
            records[first + secondChild - 1].ownerStateIndex) {
            --secondChild;
        }
        records[first + hole] = records[first + secondChild];
        hole = secondChild;
        secondChild = 2 * (hole + 1);
    }
    if (secondChild == length) {
        records[first + hole] = records[first + secondChild - 1];
        hole = secondChild - 1;
    }
    pushHeap(records, first, hole, top, value);
}

template <typename RecordArray>
inline void makeHeap(
    RecordArray& records,
    std::size_t first,
    std::size_t last) noexcept {
    const std::size_t length = last - first;
    if (length < 2) return;
    std::size_t parent = (length - 2) / 2;
    for (;;) {
        const SortedBaseDataRecord value = records[first + parent];
        adjustHeap(records, first, parent, length, value);
        if (parent == 0) break;
        --parent;
    }
}

template <typename RecordArray>
inline void popHeap(
    RecordArray& records,
    std::size_t first,
    std::size_t last) noexcept {
    const std::size_t length = last - first;
    if (length < 2) return;
    const SortedBaseDataRecord value = records[last - 1];
    records[last - 1] = records[first];
    adjustHeap(records, first, 0, length - 1, value);
}

template <typename RecordArray>
inline void sortHeap(
    RecordArray& records,
    std::size_t first,
    std::size_t last) noexcept {
    while (last - first > 1) {
        popHeap(records, first, last);
        --last;
    }
}

template <typename RecordArray>
inline void heapSortNative(
    RecordArray& records,
    std::size_t first,
    std::size_t last) noexcept {
    makeHeap(records, first, last);
    sortHeap(records, first, last);
}

template <typename RecordArray>
inline void introsortLoop(
    RecordArray& records,
    std::size_t first,
    std::size_t last,
    std::size_t depthLimit) noexcept {
    while (last - first > kInsertionSortThreshold) {
        if (depthLimit == 0) {
            heapSortNative(records, first, last);
            return;
        }
        --depthLimit;
        const std::size_t middle = first + (last - first) / 2;
        const std::int32_t pivot = medianOwner(
            records[first].ownerStateIndex,
            records[middle].ownerStateIndex,
            records[last - 1].ownerStateIndex);
        const std::size_t cut =
            unguardedPartition(records, first, last, pivot);
        introsortLoop(records, cut, last, depthLimit);
        last = cut;
    }
}

template <typename RecordArray>
inline void sortNativeRecordsWithDepth(
    RecordArray& records,
    std::size_t first,
    std::size_t last,
    std::size_t depthLimit) noexcept {
    if (last - first < 2) return;
    introsortLoop(records, first, last, depthLimit);
    finalInsertionSort(records, first, last);
}

template <typename RecordArray>
inline void sortNativeRecords(
    RecordArray& records,
    std::size_t first,
    std::size_t last) noexcept {
    std::size_t logarithm = 0;
    for (std::size_t length = last - first; length > 1; length >>= 1) {
        ++logarithm;
    }
    sortNativeRecordsWithDepth(records, first, last, 2 * logarithm);
}

} // namespace sorted_base_data_detail

// Fixed-size Game +0xA408 projection. Every BASE_DATA row contributes its
// raw +0x04 owner word, including records whose raw type +0x00 is -1.
class SortedBaseData {
public:
    using IndexArray = std::array<std::int32_t, kBaseCount>;

    [[nodiscard]] SortedBaseDataUpdateStatus update(
        const BaseRuntimeState& bases) noexcept {
        std::array<SortedBaseDataRecord, kBaseCount> records{};
        for (std::size_t index = 0; index < kBaseCount; ++index) {
            const BaseRuntimeRecord* base =
                bases.base(static_cast<std::int32_t>(index));
            if (base == nullptr) {
                return SortedBaseDataUpdateStatus::invalid_base_record;
            }
            records[index] = {
                static_cast<std::int32_t>(base->ownerStateIndex),
                static_cast<std::int32_t>(index)
            };
        }

        sorted_base_data_detail::sortNativeRecords(
            records, 0, records.size());

        IndexArray next{};
        for (std::size_t index = 0; index < kBaseCount; ++index) {
            next[index] = records[index].baseIndex;
        }
        indices_ = next;
        initialized_ = true;
        return SortedBaseDataUpdateStatus::success;
    }

    [[nodiscard]] const IndexArray& indices() const noexcept {
        return indices_;
    }

    [[nodiscard]] bool initialized() const noexcept {
        return initialized_;
    }

private:
    IndexArray indices_{};
    bool initialized_{false};
};

} // namespace hills_and_rivers::game
