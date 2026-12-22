#include "evaluate.hpp"

#include <algorithm>
#include <cstdlib>

namespace chess {

namespace {

constexpr std::array<int, 6> Values{100, 320, 330, 500, 900, 0};

// What each square is worth to each piece, as you see the board from White's
// side: the first row is row 8. Knights like the center, pawns want to
// advance, and the king hides in a corner until the queens are gone. From
// Tomasz Michniewski's "Simplified Evaluation Function"
// (chessprogramming.org/Simplified_Evaluation_Function).
using SquareTable = std::array<int, 64>;

constexpr std::array<SquareTable, 6> Middlegame{{
    {  // Pawn
          0,   0,   0,   0,   0,   0,   0,   0,
         50,  50,  50,  50,  50,  50,  50,  50,
         10,  10,  20,  30,  30,  20,  10,  10,
          5,   5,  10,  25,  25,  10,   5,   5,
          0,   0,   0,  20,  20,   0,   0,   0,
          5,  -5, -10,   0,   0, -10,  -5,   5,
          5,  10,  10, -20, -20,  10,  10,   5,
          0,   0,   0,   0,   0,   0,   0,   0},
    {  // Knight
        -50, -40, -30, -30, -30, -30, -40, -50,
        -40, -20,   0,   0,   0,   0, -20, -40,
        -30,   0,  10,  15,  15,  10,   0, -30,
        -30,   5,  15,  20,  20,  15,   5, -30,
        -30,   0,  15,  20,  20,  15,   0, -30,
        -30,   5,  10,  15,  15,  10,   5, -30,
        -40, -20,   0,   5,   5,   0, -20, -40,
        -50, -40, -30, -30, -30, -30, -40, -50},
    {  // Bishop
        -20, -10, -10, -10, -10, -10, -10, -20,
        -10,   0,   0,   0,   0,   0,   0, -10,
        -10,   0,   5,  10,  10,   5,   0, -10,
        -10,   5,   5,  10,  10,   5,   5, -10,
        -10,   0,  10,  10,  10,  10,   0, -10,
        -10,  10,  10,  10,  10,  10,  10, -10,
        -10,   5,   0,   0,   0,   0,   5, -10,
        -20, -10, -10, -10, -10, -10, -10, -20},
    {  // Rook
          0,   0,   0,   0,   0,   0,   0,   0,
          5,  10,  10,  10,  10,  10,  10,   5,
         -5,   0,   0,   0,   0,   0,   0,  -5,
         -5,   0,   0,   0,   0,   0,   0,  -5,
         -5,   0,   0,   0,   0,   0,   0,  -5,
         -5,   0,   0,   0,   0,   0,   0,  -5,
         -5,   0,   0,   0,   0,   0,   0,  -5,
          0,   0,   0,   5,   5,   0,   0,   0},
    {  // Queen
        -20, -10, -10,  -5,  -5, -10, -10, -20,
        -10,   0,   0,   0,   0,   0,   0, -10,
        -10,   0,   5,   5,   5,   5,   0, -10,
         -5,   0,   5,   5,   5,   5,   0,  -5,
          0,   0,   5,   5,   5,   5,   0,  -5,
        -10,   5,   5,   5,   5,   5,   0, -10,
        -10,   0,   5,   0,   0,   0,   0, -10,
        -20, -10, -10,  -5,  -5, -10, -10, -20},
    {  // King, while there are pieces around to attack it
        -30, -40, -40, -50, -50, -40, -40, -30,
        -30, -40, -40, -50, -50, -40, -40, -30,
        -30, -40, -40, -50, -50, -40, -40, -30,
        -30, -40, -40, -50, -50, -40, -40, -30,
        -20, -30, -30, -40, -40, -30, -30, -20,
        -10, -20, -20, -20, -20, -20, -20, -10,
         20,  20,   0,   0,   0,   0,  20,  20,
         20,  30,  10,   0,   0,  10,  30,  20},
}};

constexpr SquareTable KingEndgame{
        -50, -40, -30, -20, -20, -30, -40, -50,
        -30, -20, -10,   0,   0, -10, -20, -30,
        -30, -10,  20,  30,  30,  20, -10, -30,
        -30, -10,  30,  40,  40,  30, -10, -30,
        -30, -10,  30,  40,  40,  30, -10, -30,
        -30, -10,  20,  30,  30,  20, -10, -30,
        -30, -30,   0,   0,   0,   0, -30, -30,
        -50, -30, -30, -30, -30, -30, -30, -50};

/// Where a square is in the tables above, seen from that color's own side.
constexpr std::size_t seenBy(Color c, Square s) { return static_cast<std::size_t>(c == White ? s ^ 56 : s); }

/// 24 with every piece on the board, 0 with only kings and pawns.
int piecesLeft(const Position& p) {
    int total = 0;
    for (Color c : {White, Black})
        total += std::popcount(p.pieces(c, Knight)) + std::popcount(p.pieces(c, Bishop)) +
                 2 * std::popcount(p.pieces(c, Rook)) + 4 * std::popcount(p.pieces(c, Queen));
    return std::min(total, 24);  // Promotions can make it more.
}

int score(const Position& p, Color c, int phase) {
    int total = 0;
    for (PieceType type : {Pawn, Knight, Bishop, Rook, Queen}) {
        Bitboard pieces = p.pieces(c, type);
        while (pieces)
            total += Values[type] + Middlegame[type][seenBy(c, popSquare(pieces))];
    }
    // The king's table changes gradually, so trading a piece never makes the score jump.
    const std::size_t king = seenBy(c, p.kingSquare(c));
    return total + (Middlegame[King][king] * phase + KingEndgame[king] * (24 - phase)) / 24;
}

/// Checkmating a lone king means driving it to the edge with our own king's
/// help. That can be further away than the search sees, so show the way.
int chaseLoneKing(const Position& p, Color winner) {
    const Square king = p.kingSquare(winner), target = p.kingSquare(~winner);
    const int fromCenter = std::max(3 - fileOf(target), fileOf(target) - 4) + std::max(3 - rankOf(target), rankOf(target) - 4);
    const int apart = std::abs(fileOf(king) - fileOf(target)) + std::abs(rankOf(king) - rankOf(target));
    return 20 * fromCenter + 8 * (14 - apart);
}

}  // namespace

int pieceValue(PieceType type) { return Values[type]; }

int evaluate(const Position& p) {
    const int phase = piecesLeft(p);
    const Color us = p.sideToMove();
    int total = score(p, us, phase) - score(p, ~us, phase);
    for (Color c : {White, Black}) {
        const bool theirKingIsAlone = p.pieces(~c) == p.pieces(~c, King);
        const bool canMate = (p.pieces(c, Rook) | p.pieces(c, Queen)) != 0 || std::popcount(p.pieces(c, Bishop)) > 1;
        if (theirKingIsAlone && canMate)
            total += c == us ? chaseLoneKing(p, c) : -chaseLoneKing(p, c);
    }
    return total;
}

bool insufficientMaterial(const Position& p) {
    for (Color c : {White, Black})
        if (p.pieces(c, Pawn) | p.pieces(c, Rook) | p.pieces(c, Queen))
            return false;
    return std::popcount(p.occupied()) <= 3;
}

}  // namespace chess
