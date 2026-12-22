#pragma once

#include <atomic>
#include <chrono>
#include <functional>
#include <vector>

#include "movegen.hpp"
#include "table.hpp"

namespace chess {

/// Scores near this mean checkmate: MateScore minus the number of half-moves until it.
inline constexpr int MateScore = 30000;
inline constexpr int MaxDepth = 64;

/// Moves until checkmate, positive if the side to move wins, or 0 if the score isn't a forced mate.
int mateIn(int score);

struct SearchLimits {
    int depth = MaxDepth;
    std::chrono::milliseconds time = std::chrono::milliseconds::max();
    /// Off means trying everything: nothing is skipped or remembered. Only the
    /// tests do that, to prove that the shortcuts never change the answer.
    bool shortcuts = true;
    /// Off means never guessing that a move isn't worth a deep look. Guesses
    /// let it look much deeper, but unlike the shortcuts they can be wrong.
    bool guesses = true;
    /// Another thread can set this to end the search early, as if time ran out.
    const std::atomic<bool>* stop = nullptr;
};

struct SearchResult {
    Move best;
    int score = 0;  // For the side to move, in hundredths of a pawn.
    int depth = 0;  // Half-moves looked ahead, before following captures to the end.
    std::uint64_t positions = 0;
    std::vector<Move> line;  // What it expects both sides to play.
};

/// Finds the best move. `history` is every position of the game so far, the
/// current one last: without it, repeating a position can't be recognized.
/// There must be a legal move. `onDepth` hears about each finished depth.
/// Pass the same table for every move of a game and it keeps what it learned.
SearchResult search(const std::vector<Position>& history, const SearchLimits& limits,
                    const std::function<void(const SearchResult&)>& onDepth = {},
                    TranspositionTable* table = nullptr);

}  // namespace chess
