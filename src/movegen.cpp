#include "movegen.hpp"

#include "attacks.hpp"

namespace chess {

namespace {

enum class Wanted { All, CapturesAndPromotions };

/// Finds legal moves directly, instead of trying each one: it first works out
/// what's giving check and which pieces are pinned, and then only lists moves
/// that respect both.
class Generator {
public:
    Generator(const Position& position, Wanted wanted)
        : p_(position), wanted_(wanted), us_(p_.sideToMove()), them_(~us_), king_(p_.kingSquare(us_)),
          occupied_(p_.occupied()) {}

    MoveList run() {
        const Bitboard checkers = p_.attackers(king_, them_, occupied_);
        const bool doubleCheck = (checkers & (checkers - 1)) != 0;
        if (!doubleCheck) {  // Otherwise only the king can move.
            if (checkers)    // Take the piece giving check, or get in its way.
                allowed_ = checkers | between(king_, std::countr_zero(checkers));
            findPinned();
            pawnMoves();
            const Bitboard targets = allowed_ & wantedSquares();
            pieceMoves(Knight, targets);
            pieceMoves(Bishop, targets);
            pieceMoves(Rook, targets);
            pieceMoves(Queen, targets);
        }
        kingMoves();
        if (!checkers && wanted_ == Wanted::All)
            castling();
        return moves_;
    }

private:
    Bitboard wantedSquares() const { return wanted_ == Wanted::All ? ~p_.pieces(us_) : p_.pieces(them_); }

    void findPinned() {
        const Bitboard queens = p_.pieces(them_, Queen);
        Bitboard aimedAtKing = (rookAttacks(king_, 0) & (p_.pieces(them_, Rook) | queens)) |
                               (bishopAttacks(king_, 0) & (p_.pieces(them_, Bishop) | queens));
        while (aimedAtKing) {
            const Bitboard inTheWay = between(king_, popSquare(aimedAtKing)) & occupied_;
            if (std::popcount(inTheWay) == 1)
                pinned_ |= inTheWay & p_.pieces(us_);
        }
    }

    /// A pinned piece may still move along the line it's pinned on.
    Bitboard freedom(Square from) const { return pinned_ & bit(from) ? lineThrough(king_, from) : ~Bitboard{0}; }

    void add(Square from, Square to, PieceType promotion = NoPiece) {
        moves_.add({static_cast<std::int8_t>(from), static_cast<std::int8_t>(to), promotion});
    }

    void addAll(Square from, Bitboard targets) {
        while (targets)
            add(from, popSquare(targets));
    }

    void addPawnMove(Square from, Square to) {
        if (rankOf(to) == 0 || rankOf(to) == 7) {
            for (PieceType piece : {Queen, Rook, Bishop, Knight})
                add(from, to, piece);
        } else {
            add(from, to);
        }
    }

    void pawnMoves() {
        const int forward = us_ == White ? 8 : -8;
        const int startRank = us_ == White ? 1 : 6;
        const int lastRank = us_ == White ? 7 : 0;
        const Bitboard enPassant = p_.enPassant() == NoSquare ? 0 : bit(p_.enPassant());

        Bitboard pawns = p_.pieces(us_, Pawn);
        while (pawns) {
            const Square from = popSquare(pawns);
            const Bitboard mayGo = allowed_ & freedom(from);
            const Square one = from + forward;
            if (!(occupied_ & bit(one)) && (wanted_ == Wanted::All || rankOf(one) == lastRank)) {
                if (mayGo & bit(one))
                    addPawnMove(from, one);
                const Square two = one + forward;
                if (rankOf(from) == startRank && !(occupied_ & bit(two)) && (mayGo & bit(two)))
                    add(from, two);
            }
            Bitboard captures = pawnAttacks(us_, from) & ((p_.pieces(them_) & mayGo) | enPassant);
            while (captures) {
                const Square to = popSquare(captures);
                if (bit(to) != enPassant || enPassantIsSafe(from, to))
                    addPawnMove(from, to);
            }
        }
    }

    /// En passant empties two squares at once, so pins don't tell the whole
    /// story. It's rare enough to just look at the board as it would be.
    bool enPassantIsSafe(Square from, Square to) const {
        const Bitboard captured = bit(makeSquare(fileOf(to), rankOf(from)));
        const Bitboard after = (occupied_ ^ bit(from) ^ captured) | bit(to);
        return (p_.attackers(king_, them_, after) & ~captured) == 0;
    }

    void pieceMoves(PieceType type, Bitboard targets) {
        Bitboard pieces = p_.pieces(us_, type);
        while (pieces) {
            const Square from = popSquare(pieces);
            Bitboard reach = 0;
            if (type == Knight) reach = knightAttacks(from);
            if (type == Bishop || type == Queen) reach |= bishopAttacks(from, occupied_);
            if (type == Rook || type == Queen) reach |= rookAttacks(from, occupied_);
            addAll(from, reach & targets & freedom(from));
        }
    }

    void kingMoves() {
        // Without the king on the board: stepping straight back from a rook is still check.
        const Bitboard withoutKing = occupied_ ^ bit(king_);
        Bitboard targets = kingAttacks(king_) & wantedSquares();
        while (targets) {
            const Square to = popSquare(targets);
            if (!p_.attackers(to, them_, withoutKing))
                add(king_, to);
        }
    }

    void castling() {
        const CastlingRight kingside = us_ == White ? WhiteKingside : BlackKingside;
        const CastlingRight queenside = us_ == White ? WhiteQueenside : BlackQueenside;
        if (p_.canCastle(kingside) && !(occupied_ & (bit(king_ + 1) | bit(king_ + 2))) &&
            !p_.isAttacked(king_ + 1, them_) && !p_.isAttacked(king_ + 2, them_))
            add(king_, king_ + 2);
        if (p_.canCastle(queenside) && !(occupied_ & (bit(king_ - 1) | bit(king_ - 2) | bit(king_ - 3))) &&
            !p_.isAttacked(king_ - 1, them_) && !p_.isAttacked(king_ - 2, them_))
            add(king_, king_ - 2);
    }

    const Position& p_;
    const Wanted wanted_;
    const Color us_, them_;
    const Square king_;
    const Bitboard occupied_;
    Bitboard allowed_ = ~Bitboard{0};  // Where a move must end to deal with a check.
    Bitboard pinned_ = 0;              // Our pieces that shield the king.
    MoveList moves_;
};

}  // namespace

MoveList legalMoves(const Position& position) { return Generator(position, Wanted::All).run(); }

MoveList legalCaptures(const Position& position) {
    return Generator(position, Wanted::CapturesAndPromotions).run();
}

}  // namespace chess
