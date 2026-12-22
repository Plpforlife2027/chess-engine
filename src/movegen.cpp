#include "movegen.hpp"

#include <utility>

namespace chess {

namespace {

constexpr bool onBoard(int file, int rank) { return file >= 0 && file < 8 && rank >= 0 && rank < 8; }

using Steps = std::array<std::pair<int, int>, 8>;
constexpr Steps KnightSteps{{{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}}};
constexpr Steps KingSteps{{{0, 1}, {1, 1}, {1, 0}, {1, -1}, {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}}};

/// Knights and kings reach the same squares whatever else is on the board, so
/// the compiler works them all out once.
constexpr std::array<Bitboard, 64> stepTable(const Steps& steps) {
    std::array<Bitboard, 64> table{};
    for (Square s = 0; s < 64; s++)
        for (auto [file, rank] : steps)
            if (onBoard(fileOf(s) + file, rankOf(s) + rank))
                table[static_cast<std::size_t>(s)] |= bit(makeSquare(fileOf(s) + file, rankOf(s) + rank));
    return table;
}
constexpr auto KnightTable = stepTable(KnightSteps);
constexpr auto KingTable = stepTable(KingSteps);

/// Walks from a square in one direction until the edge or the first piece.
Bitboard walk(Square s, int fileStep, int rankStep, Bitboard occupied) {
    Bitboard reached = 0;
    int file = fileOf(s) + fileStep, rank = rankOf(s) + rankStep;
    while (onBoard(file, rank)) {
        Bitboard square = bit(makeSquare(file, rank));
        reached |= square;
        if (occupied & square)
            break;
        file += fileStep;
        rank += rankStep;
    }
    return reached;
}

void addMoves(MoveList& moves, Square from, Bitboard targets) {
    while (targets) {
        Square to = popSquare(targets);
        moves.add({static_cast<std::int8_t>(from), static_cast<std::int8_t>(to)});
    }
}

void addPawnMove(MoveList& moves, Square from, Square to) {
    auto f = static_cast<std::int8_t>(from), t = static_cast<std::int8_t>(to);
    if (rankOf(to) == 0 || rankOf(to) == 7) {
        for (PieceType piece : {Queen, Rook, Bishop, Knight})
            moves.add({f, t, piece});
    } else {
        moves.add({f, t});
    }
}

void addPawnMoves(const Position& p, MoveList& moves) {
    const Color us = p.sideToMove();
    const int forward = us == White ? 8 : -8;
    const int startRank = us == White ? 1 : 6;
    const Bitboard occupied = p.occupied();

    Bitboard targets = p.pieces(~us);
    if (p.enPassant() != NoSquare)
        targets |= bit(p.enPassant());

    Bitboard pawns = p.pieces(us, Pawn);
    while (pawns) {
        Square from = popSquare(pawns);
        Square one = from + forward;
        if (!(occupied & bit(one))) {
            addPawnMove(moves, from, one);
            Square two = one + forward;
            if (rankOf(from) == startRank && !(occupied & bit(two)))
                addPawnMove(moves, from, two);
        }
        Bitboard captures = pawnAttacks(us, from) & targets;
        while (captures)
            addPawnMove(moves, from, popSquare(captures));
    }
}

void addCastling(const Position& p, MoveList& moves) {
    const Color us = p.sideToMove();
    const Square king = p.kingSquare(us);
    if (p.isAttacked(king, ~us))
        return;  // Not out of check.

    const CastlingRight kingside = us == White ? WhiteKingside : BlackKingside;
    const CastlingRight queenside = us == White ? WhiteQueenside : BlackQueenside;
    const Bitboard occupied = p.occupied();

    // The square the king passes must be safe too. The one it lands on is
    // checked with every other move, in legalMoves.
    if (p.canCastle(kingside) && !(occupied & (bit(king + 1) | bit(king + 2))) && !p.isAttacked(king + 1, ~us))
        addMoves(moves, king, bit(king + 2));
    if (p.canCastle(queenside) && !(occupied & (bit(king - 1) | bit(king - 2) | bit(king - 3))) &&
        !p.isAttacked(king - 1, ~us))
        addMoves(moves, king, bit(king - 2));
}

}  // namespace

Bitboard pawnAttacks(Color c, Square s) {
    const int rank = rankOf(s) + (c == White ? 1 : -1);
    Bitboard result = 0;
    for (int file : {fileOf(s) - 1, fileOf(s) + 1})
        if (onBoard(file, rank))
            result |= bit(makeSquare(file, rank));
    return result;
}

Bitboard knightAttacks(Square s) { return KnightTable[static_cast<std::size_t>(s)]; }
Bitboard kingAttacks(Square s) { return KingTable[static_cast<std::size_t>(s)]; }

Bitboard bishopAttacks(Square s, Bitboard occupied) {
    return walk(s, 1, 1, occupied) | walk(s, 1, -1, occupied) | walk(s, -1, 1, occupied) | walk(s, -1, -1, occupied);
}

Bitboard rookAttacks(Square s, Bitboard occupied) {
    return walk(s, 0, 1, occupied) | walk(s, 0, -1, occupied) | walk(s, 1, 0, occupied) | walk(s, -1, 0, occupied);
}

MoveList legalMoves(const Position& p) {
    const Color us = p.sideToMove();
    const Bitboard occupied = p.occupied();
    const Bitboard notOurs = ~p.pieces(us);

    // First every move the pieces can make, even if it leaves the king in check.
    MoveList candidates;
    addPawnMoves(p, candidates);
    for (PieceType type : {Knight, Bishop, Rook, Queen, King}) {
        Bitboard pieces = p.pieces(us, type);
        while (pieces) {
            Square from = popSquare(pieces);
            Bitboard reach = 0;
            if (type == Knight) reach = knightAttacks(from);
            if (type == King) reach = kingAttacks(from);
            if (type == Bishop || type == Queen) reach |= bishopAttacks(from, occupied);
            if (type == Rook || type == Queen) reach |= rookAttacks(from, occupied);
            addMoves(candidates, from, reach & notOurs);
        }
    }
    addCastling(p, candidates);

    // Then keep the ones after which the king is safe. Trying each move is
    // slow, but handles pins, checks and en passant without special cases.
    MoveList legal;
    for (Move move : candidates) {
        Position next = p.after(move);
        if (!next.isAttacked(next.kingSquare(us), ~us))
            legal.add(move);
    }
    return legal;
}

}  // namespace chess
