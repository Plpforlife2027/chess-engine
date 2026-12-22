#include "attacks.hpp"

#include <array>
#include <cstddef>
#include <utility>
#include <vector>

namespace chess {

namespace {

using SquareSets = std::array<Bitboard, 64>;

constexpr bool onBoard(int file, int rank) { return file >= 0 && file < 8 && rank >= 0 && rank < 8; }
constexpr std::size_t index(Square s) { return static_cast<std::size_t>(s); }

/// Pawns, knights and kings reach the same squares whatever else is on the
/// board, so the compiler works them all out once.
template <std::size_t N>
constexpr SquareSets stepTable(const std::array<std::pair<int, int>, N>& steps) {
    SquareSets table{};
    for (Square s = 0; s < 64; s++)
        for (auto [file, rank] : steps)
            if (onBoard(fileOf(s) + file, rankOf(s) + rank))
                table[index(s)] |= bit(makeSquare(fileOf(s) + file, rankOf(s) + rank));
    return table;
}

using Steps2 = std::array<std::pair<int, int>, 2>;
using Steps8 = std::array<std::pair<int, int>, 8>;
constexpr std::array<SquareSets, 2> PawnTable{stepTable(Steps2{{{-1, 1}, {1, 1}}}), stepTable(Steps2{{{-1, -1}, {1, -1}}})};
constexpr SquareSets KnightTable =
    stepTable(Steps8{{{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}}});
constexpr SquareSets KingTable =
    stepTable(Steps8{{{0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}}});

using Directions = std::array<std::pair<int, int>, 4>;
constexpr Directions RookDirections{{{0, 1}, {0, -1}, {1, 0}, {-1, 0}}};
constexpr Directions BishopDirections{{{1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};

/// Walks from a square in one direction until the edge or the first piece.
Bitboard walk(Square s, std::pair<int, int> step, Bitboard occupied) {
    Bitboard reached = 0;
    int file = fileOf(s) + step.first, rank = rankOf(s) + step.second;
    while (onBoard(file, rank)) {
        const Bitboard square = bit(makeSquare(file, rank));
        reached |= square;
        if (occupied & square)
            break;
        file += step.first;
        rank += step.second;
    }
    return reached;
}

/// Every answer walk() can give for rooks or bishops, looked up in one step.
///
/// Only the pieces standing in a slider's way matter: at most 12 squares, so
/// at most 4,096 different cases per square. Multiplying those squares by the
/// right number (a "magic" number) gathers them into the top bits, which then
/// say where in the table the answer is. The numbers are found by trying
/// random ones until no two cases with different answers collide.
class SliderTable {
public:
    explicit SliderTable(const Directions& directions) {
        for (Square s = 0; s < 64; s++)
            fill(s, directions);
    }

    Bitboard attacks(Square s, Bitboard occupied) const {
        const Entry& e = entries_[index(s)];
        return answers_[e.start + (((occupied & e.mask) * e.magic) >> e.shift)];
    }

private:
    struct Entry {
        Bitboard mask = 0;  // The squares where a piece would be in the way.
        std::uint64_t magic = 0;
        std::size_t start = 0;
        int shift = 0;
    };

    void fill(Square s, const Directions& directions) {
        Entry& e = entries_[index(s)];
        for (auto step : directions) {
            // The last square of a ray doesn't matter: the slider stops there anyway.
            Bitboard ray = walk(s, step, 0);
            while (ray) {
                const Square target = popSquare(ray);
                if (onBoard(fileOf(target) + step.first, rankOf(target) + step.second))
                    e.mask |= bit(target);
            }
        }

        std::vector<Bitboard> blockers, reached;
        Bitboard some = 0;
        do {  // Every subset of the mask.
            blockers.push_back(some);
            Bitboard squares = 0;
            for (auto step : directions)
                squares |= walk(s, step, some);
            reached.push_back(squares);
            some = (some - e.mask) & e.mask;
        } while (some);

        e.shift = 64 - std::popcount(e.mask);
        e.start = answers_.size();
        answers_.resize(e.start + blockers.size());
        std::vector<int> usedInTry(blockers.size(), 0);
        for (int attempt = 1;; attempt++) {
            e.magic = random() & random() & random();  // Few bits set works best.
            bool collided = false;
            for (std::size_t i = 0; i < blockers.size() && !collided; i++) {
                const std::size_t slot = (blockers[i] * e.magic) >> e.shift;
                collided = usedInTry[slot] == attempt && answers_[e.start + slot] != reached[i];
                usedInTry[slot] = attempt;
                answers_[e.start + slot] = reached[i];
            }
            if (!collided)
                return;
        }
    }

    std::uint64_t random() { return mix(seed_ += 0x9E3779B97F4A7C15ULL); }

    std::array<Entry, 64> entries_{};
    std::vector<Bitboard> answers_;
    std::uint64_t seed_ = 0;
};

const SliderTable Rooks(RookDirections);
const SliderTable Bishops(BishopDirections);

struct Lines {
    std::array<SquareSets, 64> between{}, through{};

    Lines() {
        for (Square a = 0; a < 64; a++)
            for (const Directions& directions : {RookDirections, BishopDirections})
                for (auto step : directions) {
                    const Bitboard ray = walk(a, step, 0);
                    const Bitboard whole = ray | bit(a) | walk(a, {-step.first, -step.second}, 0);
                    Bitboard targets = ray;
                    while (targets) {
                        const Square b = popSquare(targets);
                        through[index(a)][index(b)] = whole;
                        between[index(a)][index(b)] = walk(a, step, bit(b)) & ~bit(b);
                    }
                }
    }
};
const Lines AllLines;

}  // namespace

Bitboard pawnAttacks(Color c, Square s) { return PawnTable[c][index(s)]; }
Bitboard knightAttacks(Square s) { return KnightTable[index(s)]; }
Bitboard kingAttacks(Square s) { return KingTable[index(s)]; }
Bitboard bishopAttacks(Square s, Bitboard occupied) { return Bishops.attacks(s, occupied); }
Bitboard rookAttacks(Square s, Bitboard occupied) { return Rooks.attacks(s, occupied); }
Bitboard between(Square a, Square b) { return AllLines.between[index(a)][index(b)]; }
Bitboard lineThrough(Square a, Square b) { return AllLines.through[index(a)][index(b)]; }

}  // namespace chess
