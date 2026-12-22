#pragma once

#include "position.hpp"

namespace chess {

/// How good a position looks for the side to move, without looking ahead, in
/// hundredths of a pawn: +100 is one pawn better.
int evaluate(const Position& position);

/// What a piece is worth, in the same unit. The king has no price.
int pieceValue(PieceType type);

/// Neither side has enough left to ever give checkmate: king against king,
/// or king and one knight or bishop against king.
bool insufficientMaterial(const Position& position);

}  // namespace chess
