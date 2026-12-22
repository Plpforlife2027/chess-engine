#pragma once

#include <bit>
#include <cstdint>
#include <string>

namespace chess {

/// One bit per square: bit 0 is a1, bit 7 is h1, bit 63 is h8. The whole
/// board's white pawns, for example, fit in one number, and questions like
/// "which are attacked?" become a single AND.
using Bitboard = std::uint64_t;

/// 0 is a1, 1 is b1, ... 63 is h8.
using Square = int;
inline constexpr Square NoSquare = -1;

enum Color : std::uint8_t { White, Black };
enum PieceType : std::uint8_t { Pawn, Knight, Bishop, Rook, Queen, King, NoPiece };

constexpr Color operator~(Color c) { return c == White ? Black : White; }

constexpr int fileOf(Square s) { return s & 7; }
constexpr int rankOf(Square s) { return s >> 3; }
constexpr Square makeSquare(int file, int rank) { return rank * 8 + file; }
constexpr Bitboard bit(Square s) { return Bitboard{1} << s; }

/// Removes the lowest square from the set and returns it. The set must not be empty.
inline Square popSquare(Bitboard& set) {
    Square s = std::countr_zero(set);
    set &= set - 1;
    return s;
}

/// Scrambles a number, so that 1, 2, 3... become unrelated 64-bit numbers (SplitMix64).
constexpr std::uint64_t mix(std::uint64_t n) {
    n = (n ^ (n >> 30)) * 0xBF58476D1CE4E5B9ULL;
    n = (n ^ (n >> 27)) * 0x94D049BB133111EBULL;
    return n ^ (n >> 31);
}

inline std::string squareName(Square s) {
    return {static_cast<char>('a' + fileOf(s)), static_cast<char>('1' + rankOf(s))};
}

/// A move, by where the piece starts and ends. Castling is the king's move of
/// two squares.
struct Move {
    std::int8_t from = 0;
    std::int8_t to = 0;
    PieceType promotion = NoPiece;

    bool operator==(const Move&) const = default;

    /// The usual notation between chess programs: e2e4, or e7e8q for a promotion.
    std::string toString() const {
        std::string text = squareName(from) + squareName(to);
        if (promotion != NoPiece)
            text += "pnbrqk"[promotion];
        return text;
    }
};

}  // namespace chess
