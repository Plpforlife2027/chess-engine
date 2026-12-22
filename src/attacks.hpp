#pragma once

#include "types.hpp"

namespace chess {

/// Squares a piece attacks. A sliding piece stops at the first piece in its
/// way, and that square counts as attacked, whoever stands on it.
Bitboard pawnAttacks(Color c, Square s);
Bitboard knightAttacks(Square s);
Bitboard kingAttacks(Square s);
Bitboard bishopAttacks(Square s, Bitboard occupied);
Bitboard rookAttacks(Square s, Bitboard occupied);

/// The squares strictly between two squares on the same row, column or
/// diagonal; empty if they don't share one.
Bitboard between(Square a, Square b);

/// The whole row, column or diagonal through both squares, edge to edge.
Bitboard lineThrough(Square a, Square b);

}  // namespace chess
