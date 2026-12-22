#pragma once

#include <array>
#include <cstddef>

#include "position.hpp"

namespace chess {

/// A list of moves that never allocates memory. No known chess position has
/// more than 218 legal moves, so 256 is enough.
class MoveList {
public:
    void add(Move m) { moves_[size_++] = m; }
    std::size_t size() const { return size_; }
    bool empty() const { return size_ == 0; }
    const Move* begin() const { return moves_.data(); }
    const Move* end() const { return moves_.data() + size_; }

private:
    std::array<Move, 256> moves_;
    std::size_t size_ = 0;
};

/// Every move the rules allow. If it's empty, the game is over: checkmate if
/// the side to move is in check, stalemate if not.
MoveList legalMoves(const Position& position);

/// Only the legal captures and promotions.
MoveList legalCaptures(const Position& position);

}  // namespace chess
