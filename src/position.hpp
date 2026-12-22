#pragma once

#include <array>
#include <string>
#include <string_view>

#include "types.hpp"

namespace chess {

enum CastlingRight : std::uint8_t {
    WhiteKingside = 1,
    WhiteQueenside = 2,
    BlackKingside = 4,
    BlackQueenside = 8,
};

inline constexpr std::string_view StartFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

/// Everything about one moment of a game: the pieces, whose turn it is, and
/// what the rules need to remember (castling, en passant, the 50-move count).
class Position {
public:
    /// Reads FEN, the standard one-line notation for a position. Throws
    /// std::invalid_argument if it's malformed or can't be a chess position.
    static Position fromFen(std::string_view fen);
    std::string toFen() const;

    Color sideToMove() const { return side_; }
    Bitboard pieces(Color c) const { return byColor_[c]; }
    Bitboard pieces(Color c, PieceType t) const { return byPiece_[c][t]; }
    Bitboard occupied() const { return byColor_[White] | byColor_[Black]; }
    PieceType pieceOn(Color c, Square s) const {
        return byColor_[c] & bit(s) ? board_[static_cast<std::size_t>(s)] : NoPiece;
    }
    Square kingSquare(Color c) const { return std::countr_zero(byPiece_[c][King]); }

    bool canCastle(CastlingRight right) const { return (castling_ & right) != 0; }

    /// The square a pawn just skipped with a double step, or NoSquare.
    Square enPassant() const { return enPassant_; }

    /// Half-moves since the last capture or pawn move; at 100 the game is a draw.
    int halfmoveClock() const { return halfmoves_; }

    /// That color's pieces that attack a square, if these squares were occupied.
    Bitboard attackers(Square s, Color by, Bitboard occupied) const;
    bool isAttacked(Square s, Color by) const { return attackers(s, by, occupied()) != 0; }
    bool inCheck() const { return isAttacked(kingSquare(side_), ~side_); }

    /// The position after a move. It must come from this position's move list:
    /// nothing is checked here, because the search will do this millions of times.
    Position after(Move move) const;

    /// The position if the side to move could skip its turn. Chess doesn't allow
    /// it, but the search learns from it. The side to move can't be in check.
    Position afterPassing() const;

    /// The same position as far as repetition goes: same pieces, turn, castling and en passant.
    bool samePlacement(const Position& other) const { return key() == other.key(); }

    /// One number that stands for all of that. Two different positions could
    /// share one, but with 64 bits that's too unlikely to matter.
    std::uint64_t key() const;

    /// A picture of the board, for the terminal.
    std::string toString() const;

private:
    Position() { board_.fill(NoPiece); }
    void put(Color c, PieceType t, Square s);
    void remove(Color c, PieceType t, Square s);
    void requireValid() const;

    std::array<std::array<Bitboard, 6>, 2> byPiece_{};
    std::array<Bitboard, 2> byColor_{};
    std::array<PieceType, 64> board_;  // The same pieces again, by square.
    std::uint64_t piecesKey_ = 0;
    Color side_ = White;
    std::uint8_t castling_ = 0;
    Square enPassant_ = NoSquare;
    int halfmoves_ = 0;
    int fullmoves_ = 1;
};

}  // namespace chess
