#include "perft.hpp"

#include "movegen.hpp"

namespace chess {

std::uint64_t perft(const Position& position, int depth) {
    if (depth == 0)
        return 1;

    const MoveList moves = legalMoves(position);
    if (depth == 1)
        return moves.size();  // No need to play the last move to count it.

    std::uint64_t count = 0;
    for (Move move : moves)
        count += perft(position.after(move), depth - 1);
    return count;
}

}  // namespace chess
