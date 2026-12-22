#include "game.hpp"

#include <algorithm>

#include "evaluate.hpp"

namespace chess {

std::optional<Move> Game::findMove(std::string_view text) const {
    for (Move move : legalMoves(position()))
        if (move.toString() == text)
            return move;
    return std::nullopt;
}

bool Game::undo() {
    if (positions_.size() < 2)
        return false;
    positions_.pop_back();
    return true;
}

GameState Game::state() const {
    if (legalMoves(position()).empty())
        return position().inCheck() ? GameState::Checkmate : GameState::Stalemate;
    if (insufficientMaterial(position()))
        return GameState::InsufficientMaterial;
    if (position().halfmoveClock() >= 100)
        return GameState::FiftyMoves;
    const auto same = std::count_if(positions_.begin(), positions_.end(),
                                    [&](const Position& p) { return p.samePlacement(position()); });
    return same >= 3 ? GameState::Repetition : GameState::Playing;
}

}  // namespace chess
