#include "position.hpp"

#include <charconv>
#include <stdexcept>
#include <vector>

#include "attacks.hpp"

namespace chess {

namespace {

constexpr std::string_view PieceLetters = "PNBRQKpnbrqk";

constexpr Square A1 = 0, E1 = 4, H1 = 7;
constexpr Square A8 = 56, E8 = 60, H8 = 63;

// A random-looking number for every piece on every square, and for the rest
// of what makes positions different. A position's key is all of its numbers
// XORed together, so a move only has to change a few ("Zobrist hashing").
constexpr auto PieceKeys = [] {
    std::array<std::uint64_t, 2 * 6 * 64> keys{};
    for (std::size_t i = 0; i < keys.size(); i++)
        keys[i] = mix((i + 1) * 0x9E3779B97F4A7C15ULL);
    return keys;
}();
constexpr auto StateKeys = [] {  // 16 castling states, Black to move, 8 en passant files.
    std::array<std::uint64_t, 16 + 1 + 8> keys{};
    for (std::size_t i = 0; i < keys.size(); i++)
        keys[i] = mix((i + 1001) * 0x9E3779B97F4A7C15ULL);
    return keys;
}();

constexpr std::uint64_t pieceKey(Color c, PieceType t, Square s) {
    return PieceKeys[static_cast<std::size_t>((c * 6 + t) * 64 + s)];
}

[[noreturn]] void reject(const std::string& why) { throw std::invalid_argument("Bad FEN: " + why); }

std::vector<std::string_view> splitWords(std::string_view text) {
    std::vector<std::string_view> words;
    while (true) {
        std::size_t start = text.find_first_not_of(' ');
        if (start == std::string_view::npos)
            return words;
        text.remove_prefix(start);
        std::size_t length = text.find(' ');
        words.push_back(text.substr(0, length));
        if (length == std::string_view::npos)
            return words;
        text.remove_prefix(length);
    }
}

int parseNumber(std::string_view text, int smallest) {
    int value = 0;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value < smallest || value > 10000)
        reject("'" + std::string(text) + "' isn't a valid move count");
    return value;
}

/// The castling rights that survive when something moves from or to a square:
/// a king or rook that has moved, or a rook that was captured, can't castle.
std::uint8_t rightsKept(Square s) {
    switch (s) {
        case A1: return static_cast<std::uint8_t>(~WhiteQueenside);
        case H1: return static_cast<std::uint8_t>(~WhiteKingside);
        case E1: return static_cast<std::uint8_t>(~(WhiteKingside | WhiteQueenside));
        case A8: return static_cast<std::uint8_t>(~BlackQueenside);
        case H8: return static_cast<std::uint8_t>(~BlackKingside);
        case E8: return static_cast<std::uint8_t>(~(BlackKingside | BlackQueenside));
        default: return 0xFF;
    }
}

}  // namespace

void Position::put(Color c, PieceType t, Square s) {
    byPiece_[c][t] |= bit(s);
    byColor_[c] |= bit(s);
    board_[static_cast<std::size_t>(s)] = t;
    piecesKey_ ^= pieceKey(c, t, s);
}

void Position::remove(Color c, PieceType t, Square s) {
    byPiece_[c][t] &= ~bit(s);
    byColor_[c] &= ~bit(s);
    board_[static_cast<std::size_t>(s)] = NoPiece;
    piecesKey_ ^= pieceKey(c, t, s);  // The same XOR twice cancels out.
}

std::uint64_t Position::key() const {
    return piecesKey_ ^ StateKeys[castling_] ^ (side_ == Black ? StateKeys[16] : 0) ^
           (enPassant_ != NoSquare ? StateKeys[17 + static_cast<std::size_t>(fileOf(enPassant_))] : 0);
}

Bitboard Position::attackers(Square s, Color by, Bitboard occupied) const {
    // Look from the square outwards: if a knight standing here would reach an
    // enemy knight, that knight reaches here. The same goes for every piece,
    // except that pawns look the other way.
    const auto& theirs = byPiece_[by];
    return (pawnAttacks(~by, s) & theirs[Pawn]) | (knightAttacks(s) & theirs[Knight]) |
           (kingAttacks(s) & theirs[King]) | (bishopAttacks(s, occupied) & (theirs[Bishop] | theirs[Queen])) |
           (rookAttacks(s, occupied) & (theirs[Rook] | theirs[Queen]));
}

Position Position::after(Move move) const {
    Position next = *this;
    const Color us = side_, them = ~side_;
    const Square from = move.from, to = move.to;
    const PieceType piece = pieceOn(us, from);
    const PieceType captured = pieceOn(them, to);

    next.remove(us, piece, from);
    if (captured != NoPiece)
        next.remove(them, captured, to);
    next.put(us, move.promotion == NoPiece ? piece : move.promotion, to);

    next.enPassant_ = NoSquare;
    if (piece == Pawn) {
        if (to == enPassant_)  // The captured pawn isn't on the square we moved to, but next to where we started.
            next.remove(them, Pawn, makeSquare(fileOf(to), rankOf(from)));
        if (to - from == 16 || from - to == 16)
            next.enPassant_ = (from + to) / 2;
    } else if (piece == King && (to - from == 2 || from - to == 2)) {
        const bool kingside = to > from;  // Castling: the rook jumps over the king.
        next.remove(us, Rook, kingside ? to + 1 : to - 2);
        next.put(us, Rook, kingside ? to - 1 : to + 1);
    }

    next.castling_ = static_cast<std::uint8_t>(castling_ & rightsKept(from) & rightsKept(to));
    next.halfmoves_ = piece == Pawn || captured != NoPiece ? 0 : halfmoves_ + 1;
    next.fullmoves_ = fullmoves_ + (us == Black ? 1 : 0);
    next.side_ = them;
    return next;
}

Position Position::afterPassing() const {
    Position next = *this;
    next.enPassant_ = NoSquare;
    next.halfmoves_ = 0;  // Nothing before this can be repeated in a real game.
    next.side_ = ~side_;
    return next;
}

Position Position::fromFen(std::string_view fen) {
    const auto words = splitWords(fen);
    if (words.size() != 4 && words.size() != 6)
        reject("expected 6 parts (or 4, without the move counts)");

    Position p;
    int file = 0, rank = 7;
    for (char c : words[0]) {
        if (c == '/') {
            if (file != 8 || rank == 0)
                reject("the board needs 8 rows of 8 squares");
            file = 0;
            rank--;
        } else if (c >= '1' && c <= '8') {
            file += c - '0';
        } else {
            std::size_t letter = PieceLetters.find(c);
            if (letter == std::string_view::npos)
                reject(std::string("unknown piece '") + c + "'");
            if (file > 7)
                reject("the board needs 8 rows of 8 squares");
            p.put(letter < 6 ? White : Black, static_cast<PieceType>(letter % 6), makeSquare(file, rank));
            file++;
        }
        if (file > 8)
            reject("the board needs 8 rows of 8 squares");
    }
    if (rank != 0 || file != 8)
        reject("the board needs 8 rows of 8 squares");

    if (words[1] != "w" && words[1] != "b")
        reject("the side to move must be w or b");
    p.side_ = words[1] == "w" ? White : Black;

    if (words[2] != "-") {
        for (char c : words[2]) {
            std::size_t right = std::string_view("KQkq").find(c);
            if (right == std::string_view::npos)
                reject("castling must be made of KQkq, or -");
            p.castling_ = static_cast<std::uint8_t>(p.castling_ | (1 << right));
        }
    }

    if (words[3] != "-") {
        if (words[3].size() != 2 || words[3][0] < 'a' || words[3][0] > 'h' || words[3][1] < '1' || words[3][1] > '8')
            reject("en passant must be a square, or -");
        p.enPassant_ = makeSquare(words[3][0] - 'a', words[3][1] - '1');
    }

    if (words.size() == 6) {
        p.halfmoves_ = parseNumber(words[4], 0);
        p.fullmoves_ = parseNumber(words[5], 1);
    }
    p.requireValid();
    return p;
}

/// The move generator relies on these, so a bad position must not get in.
void Position::requireValid() const {
    if (std::popcount(byPiece_[White][King]) != 1 || std::popcount(byPiece_[Black][King]) != 1)
        reject("each side needs exactly one king");

    constexpr Bitboard firstAndLastRank = 0xFF000000000000FFULL;
    if ((byPiece_[White][Pawn] | byPiece_[Black][Pawn]) & firstAndLastRank)
        reject("pawns can't be on the first or last row");
    if (std::popcount(byColor_[White]) > 16 || std::popcount(byColor_[Black]) > 16)
        reject("a side can't have more than 16 pieces");
    if (isAttacked(kingSquare(~side_), side_))
        reject("the side that just moved left its king in check");

    auto needs = [&](CastlingRight right, Color c, Square king, Square rook) {
        if (canCastle(right) && !((byPiece_[c][King] & bit(king)) && (byPiece_[c][Rook] & bit(rook))))
            reject("castling needs the king and rook on their first squares");
    };
    needs(WhiteKingside, White, E1, H1);
    needs(WhiteQueenside, White, E1, A1);
    needs(BlackKingside, Black, E8, H8);
    needs(BlackQueenside, Black, E8, A8);

    if (enPassant_ != NoSquare) {
        const int forward = side_ == White ? 8 : -8;  // The way the side to move goes.
        const bool rightRank = rankOf(enPassant_) == (side_ == White ? 5 : 2);
        if (!rightRank || !(byPiece_[~side_][Pawn] & bit(enPassant_ - forward)) ||
            (occupied() & (bit(enPassant_) | bit(enPassant_ + forward))))
            reject("no pawn could just have skipped the en passant square");
    }
}

std::string Position::toFen() const {
    std::string fen;
    for (int rank = 7; rank >= 0; rank--) {
        int empty = 0;
        for (int file = 0; file < 8; file++) {
            const Square s = makeSquare(file, rank);
            const PieceType white = pieceOn(White, s), black = pieceOn(Black, s);
            if (white == NoPiece && black == NoPiece) {
                empty++;
                continue;
            }
            if (empty > 0)
                fen += std::to_string(empty);
            empty = 0;
            fen += white != NoPiece ? PieceLetters[white] : PieceLetters[static_cast<std::size_t>(black) + 6];
        }
        if (empty > 0)
            fen += std::to_string(empty);
        if (rank > 0)
            fen += '/';
    }

    fen += side_ == White ? " w " : " b ";
    if (castling_ == 0)
        fen += '-';
    for (std::size_t i = 0; i < 4; i++)
        if (castling_ & (1 << i))
            fen += "KQkq"[i];
    fen += ' ';
    fen += enPassant_ == NoSquare ? "-" : squareName(enPassant_);
    return fen + ' ' + std::to_string(halfmoves_) + ' ' + std::to_string(fullmoves_);
}

std::string Position::toString() const {
    std::string text;
    for (int rank = 7; rank >= 0; rank--) {
        text += std::to_string(rank + 1) + ' ';
        for (int file = 0; file < 8; file++) {
            const Square s = makeSquare(file, rank);
            const PieceType white = pieceOn(White, s), black = pieceOn(Black, s);
            text += ' ';
            text += white != NoPiece   ? PieceLetters[white]
                    : black != NoPiece ? PieceLetters[static_cast<std::size_t>(black) + 6]
                                       : '.';
        }
        text += '\n';
    }
    return text + "   a b c d e f g h\n";
}

}  // namespace chess
