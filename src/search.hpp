#pragma once

#include <chrono>
#include <functional>
#include <vector>

#include "movegen.hpp"

namespace chess {

/// Scores near this mean checkmate: MateScore minus the number of half-moves until it.
inline constexpr int MateScore = 30000;
inline constexpr int MaxDepth = 64;

/// Moves until checkmate, positive if the side to move wins, or 0 if the score isn't a forced mate.
int mateIn(int score);

struct SearchLimits {
    int depth = MaxDepth;
    std::chrono::milliseconds time = std::chrono::milliseconds::max();
    /// Skip lines that can't change the result (alpha-beta). Only the tests
    /// turn it off, to prove that it never changes the answer.
    bool pruning = true;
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
SearchResult search(const std::vector<Position>& history, const SearchLimits& limits,
                    const std::function<void(const SearchResult&)>& onDepth = {});

}  // namespace chess
