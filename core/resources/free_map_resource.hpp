#pragma once

#include "indexed_dat.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

namespace hills_and_rivers::resources {

enum class FreeMapResourceError {
    none,
    not_loaded,
    open_failed,
    size_query_failed,
    file_too_large,
    read_failed,
    allocation_failed,
    invalid_container,
    wrong_section_count
};

// Owns the complete freemap.dat byte buffer and exposes sections by actual ID.
// ByteViews returned by section() remain valid while this object is loaded and
// is not moved, reloaded, or closed.
class FreeMapResource {
public:
    FreeMapResource() = default;

    FreeMapResource(const FreeMapResource&) = delete;
    FreeMapResource& operator=(const FreeMapResource&) = delete;

    FreeMapResource(FreeMapResource&& other) noexcept {
        moveFrom(std::move(other));
    }

    FreeMapResource& operator=(FreeMapResource&& other) noexcept {
        if (this != &other) {
            close();
            moveFrom(std::move(other));
        }
        return *this;
    }

    // Replaces the current resource. On any failure, the object is left
    // unloaded rather than silently continuing to expose a previous file.
    [[nodiscard]] FreeMapResourceError loadFromFile(
        const std::filesystem::path& path)
    {
        close();

        std::ifstream input(path, std::ios::binary | std::ios::ate);
        if (!input) {
            error_ = FreeMapResourceError::open_failed;
            return error_;
        }

        const std::streampos endPosition = input.tellg();
        if (endPosition < std::streampos{0}) {
            error_ = FreeMapResourceError::size_query_failed;
            return error_;
        }

        const std::streamoff fileLength =
            static_cast<std::streamoff>(endPosition);
        if (fileLength < 0 ||
            static_cast<std::uintmax_t>(fileLength) >
                static_cast<std::uintmax_t>(
                    std::numeric_limits<std::size_t>::max()) ||
            fileLength > std::numeric_limits<std::streamsize>::max()) {
            error_ = FreeMapResourceError::file_too_large;
            return error_;
        }

        const std::size_t byteCount = static_cast<std::size_t>(fileLength);
        try {
            bytes_.resize(byteCount);
        } catch (const std::bad_alloc&) {
            error_ = FreeMapResourceError::allocation_failed;
            return error_;
        } catch (const std::length_error&) {
            error_ = FreeMapResourceError::file_too_large;
            return error_;
        }

        input.seekg(0, std::ios::beg);
        if (!input) {
            close();
            error_ = FreeMapResourceError::read_failed;
            return error_;
        }

        if (byteCount != 0) {
            input.read(
                reinterpret_cast<char*>(bytes_.data()),
                static_cast<std::streamsize>(byteCount));
            if (!input ||
                input.gcount() != static_cast<std::streamsize>(byteCount)) {
                close();
                error_ = FreeMapResourceError::read_failed;
                return error_;
            }
        }

        view_ = IndexedDatView::parse(bytes_.data(), bytes_.size());
        if (!view_.valid()) {
            const IndexedDatError parseError = view_.error();
            close();
            parserError_ = parseError;
            error_ = FreeMapResourceError::invalid_container;
            return error_;
        }
        if (view_.sectionCount() != kFreeMapSectionCount) {
            close();
            error_ = FreeMapResourceError::wrong_section_count;
            return error_;
        }

        error_ = FreeMapResourceError::none;
        parserError_ = IndexedDatError::none;
        return error_;
    }

    void close() noexcept {
        view_ = IndexedDatView{};
        std::vector<std::uint8_t>().swap(bytes_);
        parserError_ = IndexedDatError::none;
        error_ = FreeMapResourceError::not_loaded;
    }

    [[nodiscard]] bool loaded() const noexcept {
        return error_ == FreeMapResourceError::none && view_.valid();
    }

    [[nodiscard]] FreeMapResourceError error() const noexcept {
        return error_;
    }

    [[nodiscard]] IndexedDatError parserError() const noexcept {
        return parserError_;
    }

    [[nodiscard]] std::size_t fileSize() const noexcept {
        return loaded() ? bytes_.size() : 0;
    }

    [[nodiscard]] std::size_t sectionCount() const noexcept {
        return loaded() ? view_.sectionCount() : 0;
    }

    [[nodiscard]] ByteView section(std::size_t actualMapId) const noexcept {
        if (!loaded()) {
            return {};
        }
        return freeMapSectionForActualId(view_, actualMapId);
    }

private:
    void moveFrom(FreeMapResource&& other) noexcept {
        bytes_ = std::move(other.bytes_);
        error_ = other.error_;
        parserError_ = other.parserError_;

        if (error_ == FreeMapResourceError::none) {
            view_ = IndexedDatView::parse(bytes_.data(), bytes_.size());
            if (!view_.valid() ||
                view_.sectionCount() != kFreeMapSectionCount) {
                // A moved std::vector keeps its allocation with the standard
                // allocator, but fail closed if an implementation violates
                // that expectation or the moved state is inconsistent.
                close();
            }
        } else {
            view_ = IndexedDatView{};
        }

        other.bytes_.clear();
        other.view_ = IndexedDatView{};
        other.parserError_ = IndexedDatError::none;
        other.error_ = FreeMapResourceError::not_loaded;
    }

    std::vector<std::uint8_t> bytes_;
    IndexedDatView view_{};
    FreeMapResourceError error_{FreeMapResourceError::not_loaded};
    IndexedDatError parserError_{IndexedDatError::none};
};

} // namespace hills_and_rivers::resources
