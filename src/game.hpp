#pragma once

#include <optional>
#include <string_view>
#include <vector>

#include "movegen.hpp"

namespace chess {

enum class GameState { Playing, Checkmate, Stalemate, Repetition, FiftyMoves, InsufficientMaterial };

/// A game in progress: remembers every position, for repetitions and undo.
class Game {
public:
    explicit Game(const Position& start = Position::fromFen(StartFen)) : positions_{start} {}

    const Position& position() const { return positions_.back(); }
    const std::vector<Position>& history() const { return positions_; }

    /// The legal move written like e2e4 or e7e8q, if there is one.
    std::optional<Move> findMove(std::string_view text) const;

    /// Plays a move, which must be legal.
    void play(Move move) { positions_.push_back(position().after(move)); }

    /// Takes the last move back; false if there is none.
    bool undo();

    GameState state() const;

private:
    std::vector<Position> positions_;
};

}  // namespace chess
