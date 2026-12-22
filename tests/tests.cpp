// chess-tests rules    the special rules, one by one
// chess-tests perft    counts moves in six positions, against published numbers
// chess-tests deep     the same, one or two moves deeper (about 1.5 billion)

#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "movegen.hpp"
#include "perft.hpp"

using namespace chess;

namespace {

int failures = 0;

void check(bool ok, const std::string& what) {
    if (ok)
        return;
    failures++;
    std::cout << "FAILED: " << what << '\n';
}

bool canPlay(const Position& p, std::string_view move) {
    const auto moves = legalMoves(p);
    return std::any_of(moves.begin(), moves.end(), [&](Move m) { return m.toString() == move; });
}

/// Plays moves given as text; each must be legal.
Position play(Position p, const std::vector<std::string>& moves) {
    for (const auto& text : moves) {
        const auto legal = legalMoves(p);
        const auto move = std::find_if(legal.begin(), legal.end(), [&](Move m) { return m.toString() == text; });
        if (move == legal.end()) {
            check(false, text + " should be legal in " + p.toFen());
            return p;
        }
        p = p.after(*move);
    }
    return p;
}

void checkFen(const Position& p, std::string_view expected, const std::string& what) {
    check(p.toFen() == expected, what + ": got " + p.toFen());
}

void testFen() {
    for (std::string_view fen : {StartFen, std::string_view("r3k2r/8/8/8/8/8/8/R3K2R b Kq - 12 34"),
                                 std::string_view("4k3/8/8/8/3Pp3/8/8/4K3 b - d3 0 1")})
        checkFen(Position::fromFen(fen), fen, "reading and writing a FEN");

    for (std::string_view bad : {
             "", "hello", "8/8/8/8/8/8/8/8 w - - 0 1",                // No kings.
             "4k3/8/8/8/8/8/8 w - - 0 1",                             // Seven rows.
             "4k3/9/8/8/8/8/8/4K3 w - - 0 1",                         // No such number.
             "4k3/8p/8/8/8/8/8/4K3 w - - 0 1",                        // Nine squares in a row.
             "4k3/8/8/8/8/8/8/4K3/8 w - - 0 1",                       // Nine rows.
             "4k3/8/8/8/8/8/8/4K2X w - - 0 1",                        // No such piece.
             "4k3/8/8/8/8/8/8/4K3 x - - 0 1",                         // No such side.
             "P3k3/8/8/8/8/8/8/4K3 w - - 0 1",                        // A pawn on the last row.
             "4k3/8/8/8/8/8/8/4K3 w K - 0 1",                         // Castling without a rook.
             "4k3/8/8/8/8/8/8/4K3 w - e6 0 1",                        // En passant without a pawn.
             "4k3/8/8/8/8/8/8/4K3 w - z9 0 1",                        // No such square.
             "4k3/8/8/8/8/8/8/4R1K1 w - - 0 1",                       // Black is in check, but it's White's turn.
             "4k3/8/8/8/8/8/8/4K3 w - - -1 1", "4k3/8/8/8/8/8/8/4K3 w - - 0 x",
         }) {
        bool refused = false;
        try { Position::fromFen(bad); }
        catch (const std::invalid_argument&) { refused = true; }
        check(refused, "should refuse the FEN '" + std::string(bad) + "'");
    }
}

void testCastling() {
    const auto open = Position::fromFen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1");
    checkFen(play(open, {"e1g1"}), "r3k2r/8/8/8/8/8/8/R4RK1 b kq - 1 1", "kingside castling moves the rook too");
    checkFen(play(open, {"e1c1"}), "r3k2r/8/8/8/8/8/8/2KR3R b kq - 1 1", "queenside castling moves the rook too");

    const auto rookMoved = play(open, {"h1h2", "a8a7", "h2h1", "a7a8"});
    check(!canPlay(rookMoved, "e1g1"), "no castling with a rook that has moved and come back");
    check(canPlay(rookMoved, "e1c1"), "the other rook may still castle");
    const auto rookTaken = play(open, {"h1h8"});
    check(!rookTaken.canCastle(BlackKingside), "no castling with a rook that was captured");

    check(!canPlay(Position::fromFen("4k3/8/8/8/4r3/8/8/R3K2R w KQ - 0 1"), "e1g1"), "no castling out of check");
    check(!canPlay(Position::fromFen("4k3/8/8/8/5r2/8/8/R3K2R w KQ - 0 1"), "e1g1"), "no castling through check");
    check(!canPlay(Position::fromFen("4k3/8/8/8/6r1/8/8/R3K2R w KQ - 0 1"), "e1g1"), "no castling into check");
    check(canPlay(Position::fromFen("4k3/8/8/8/1r6/8/8/R3K2R w KQ - 0 1"), "e1c1"),
          "castling is fine when only the rook passes an attacked square");
    check(!canPlay(Position::fromFen("4k3/8/8/8/8/8/8/RN2K2R w KQ - 0 1"), "e1c1"), "no castling over a piece");
}

void testEnPassant() {
    const auto start = Position::fromFen("4k3/3p4/8/4P3/8/8/8/4K3 b - - 0 1");
    const auto skipped = play(start, {"d7d5"});
    checkFen(play(skipped, {"e5d6"}), "4k3/8/3P4/8/8/8/8/4K3 b - - 0 2", "en passant removes the pawn that skipped past");
    check(!canPlay(play(skipped, {"e1e2", "e8e7"}), "e5d6"), "en passant only right after the double step");

    // Both pawns leave the row at once, and the rook would then see the king.
    check(!canPlay(Position::fromFen("4k3/8/8/K2pP2r/8/8/8/8 w - d6 0 1"), "e5d6"),
          "no en passant that uncovers a check along the row");
}

void testPromotion() {
    const auto p = Position::fromFen("3rk3/4P3/8/8/8/8/8/4K3 w - - 0 1");
    for (std::string_view move : {"e7d8q", "e7d8r", "e7d8b", "e7d8n"})
        check(canPlay(p, move), std::string(move) + " should be legal");
    check(!canPlay(p, "e7d8"), "a pawn can't stay a pawn on the last row");
    checkFen(play(p, {"e7d8n"}), "3Nk3/8/8/8/8/8/8/4K3 b - - 0 1", "promoting to a knight");
}

void testCheck() {
    check(!canPlay(Position::fromFen("4k3/8/8/8/4r3/8/4N3/4K3 w - - 0 1"), "e2c3"), "a pinned piece can't move away");
    const auto doubleCheck = Position::fromFen("4k3/8/8/8/4r3/5n2/8/R3K3 w - - 0 1");
    for (Move m : legalMoves(doubleCheck))
        check(m.from == doubleCheck.kingSquare(White), "in double check only the king can move, not " + m.toString());

    const auto mate = play(Position::fromFen(StartFen), {"f2f3", "e7e5", "g2g4", "d8h4"});
    check(legalMoves(mate).empty() && mate.inCheck(), "fool's mate is checkmate");
    const auto stalemate = Position::fromFen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
    check(legalMoves(stalemate).empty() && !stalemate.inCheck(), "stalemate isn't check");
    check(legalMoves(Position::fromFen("R6R/3Q4/1Q4Q1/4Q3/2Q4Q/Q4Q2/pp1Q4/kBNN1KB1 w - - 0 1")).size() == 218,
          "the position with the most known moves has 218");
}

struct Known {
    std::string_view name, fen;
    std::vector<std::uint64_t> counts;  // For depth 1, 2, 3, ...
    std::size_t quickDepth;
};

/// From chessprogramming.org/Perft_Results.
const std::vector<Known> Published = {
    {"start", StartFen, {20, 400, 8902, 197281, 4865609, 119060324}, 5},
    {"kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
     {48, 2039, 97862, 4085603, 193690690}, 4},
    {"endgame", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", {14, 191, 2812, 43238, 674624, 11030083, 178633661}, 6},
    {"promotions", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
     {6, 264, 9467, 422333, 15833292, 706045033}, 5},
    {"position 5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", {44, 1486, 62379, 2103487, 89941194}, 4},
    {"position 6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
     {46, 2079, 89890, 3894594, 164075551}, 4},
};

void testPerft(bool deep) {
    for (const auto& known : Published) {
        const auto position = Position::fromFen(known.fen);
        const auto start = std::chrono::steady_clock::now();
        std::uint64_t total = 0;
        const std::size_t depths = deep ? known.counts.size() : known.quickDepth;
        for (std::size_t depth = 1; depth <= depths; depth++) {
            const std::uint64_t got = perft(position, static_cast<int>(depth));
            total += got;
            check(got == known.counts[depth - 1], std::string(known.name) + " depth " + std::to_string(depth) + ": got " +
                                                      std::to_string(got) + ", should be " +
                                                      std::to_string(known.counts[depth - 1]));
        }
        const std::chrono::duration<double> seconds = std::chrono::steady_clock::now() - start;
        std::cout << known.name << ": depth " << depths << ", " << total << " moves counted, " << seconds.count() << " s\n";
    }
}

}  // namespace

int main(int argc, char** argv) {
    const std::string_view which = argc > 1 ? argv[1] : "";
    if (which == "rules") {
        testFen();
        testCastling();
        testEnPassant();
        testPromotion();
        testCheck();
    } else if (which == "perft" || which == "deep") {
        testPerft(which == "deep");
    } else {
        std::cerr << "Usage: chess-tests rules|perft|deep\n";
        return 2;
    }
    std::cout << (failures == 0 ? "All good.\n" : std::to_string(failures) + " failed.\n");
    return failures == 0 ? 0 : 1;
}
