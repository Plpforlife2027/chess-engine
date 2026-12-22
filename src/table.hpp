#pragma once

#include <cstddef>
#include <vector>

#include "types.hpp"

namespace chess {

/// What the search found out about positions it has already looked at.
/// Different move orders often reach the same position, and each new depth
/// goes through the old ones again, so this saves a lot of repeated work.
/// Known as a transposition table.
class TranspositionTable {
public:
    /// Alpha-beta often stops early, and then only knows that the score is at
    /// least or at most this much.
    enum class Bound : std::uint8_t { None, AtMost, AtLeast, Exact };

    struct Entry {
        std::uint64_t key = 0;
        std::int16_t score = 0;
        Move best;
        std::int8_t depth = 0;
        Bound bound = Bound::None;
    };

    /// Uses the largest power of two of entries that fits.
    explicit TranspositionTable(std::size_t megabytes)
        : entries_(std::bit_floor(megabytes * 1024 * 1024 / sizeof(Entry))) {}

    /// What's known about a position, or nullptr.
    const Entry* find(std::uint64_t key) const {
        const Entry& e = entries_[key & (entries_.size() - 1)];
        return e.bound != Bound::None && e.key == key ? &e : nullptr;
    }

    /// Whatever was in that place before is forgotten.
    void store(const Entry& entry) { entries_[entry.key & (entries_.size() - 1)] = entry; }

private:
    std::vector<Entry> entries_;
};

}  // namespace chess
