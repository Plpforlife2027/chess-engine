// chess-tests rules    the special rules, one by one
// chess-tests perft    counts moves in six positions, against published numbers
// chess-tests search   the AI: puzzles, shortcuts, draws, time limit
// chess-tests uci      talking to other chess programs
// chess-tests games    the AI plays whole games
// chess-tests deep     the same, one or two moves deeper (about 1.5 billion)

#include <algorithm>
#include <chrono>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "attacks.hpp"
#include "evaluate.hpp"
#include "game.hpp"
#include "movegen.hpp"
#include "perft.hpp"
#include "search.hpp"
#include "uci.hpp"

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

/// Random games reach odd positions that nobody would think of testing.
void testRandomGames() {
    std::mt19937 random(64);
    int positions = 0;
    for (int game = 0; game < 200; game++) {
        Position p = Position::fromFen(StartFen);
        for (int i = 0; i < 150; i++) {
            const auto moves = legalMoves(p);
            if (moves.empty())
                break;
            positions++;

            // The key is updated move by move, and must match one made from scratch.
            check(p.key() == Position::fromFen(p.toFen()).key(), "wrong key for " + p.toFen());

            std::vector<Move> expected;
            for (Move m : moves)
                if (m.promotion != NoPiece || p.pieceOn(~p.sideToMove(), m.to) != NoPiece ||
                    (m.to == p.enPassant() && p.pieceOn(p.sideToMove(), m.from) == Pawn))
                    expected.push_back(m);
            const auto captures = legalCaptures(p);
            check(std::equal(captures.begin(), captures.end(), expected.begin(), expected.end()),
                  "wrong captures in " + p.toFen());
            p = p.after(moves.begin()[random() % moves.size()]);
        }
    }
    std::cout << "checked " << positions << " positions from random games\n";
}

void testKeys() {
    std::vector<std::uint64_t> keys;
    for (std::string_view fen : {"r3k2r/8/8/8/3Pp3/8/8/R3K2R b KQkq - 0 1", "r3k2r/8/8/8/3Pp3/8/8/R3K2R b KQk - 0 1",
                                 "r3k2r/8/8/8/3Pp3/8/8/R3K2R b - - 0 1", "r3k2r/8/8/8/3Pp3/8/8/R3K2R w KQkq - 0 1",
                                 "r3k2r/8/8/8/3Pp3/8/8/R3K2R b KQkq d3 0 1", "r3k2r/8/8/8/2P1p3/8/8/R3K2R b KQkq - 0 1"})
        keys.push_back(Position::fromFen(fen).key());
    std::sort(keys.begin(), keys.end());
    check(std::adjacent_find(keys.begin(), keys.end()) == keys.end(), "castling, turn and en passant must change the key");
}

void testLines() {
    const Square a1 = 0, c3 = 18, d4 = 27, h8 = 63, b1 = 1, c2 = 10;
    check(between(a1, d4) == (bit(9) | bit(c3)), "b2 and c3 are between a1 and d4");
    check(between(a1, c2) == 0 && between(a1, b1) == 0, "nothing is between a1 and c2, or a1 and b1");
    check(lineThrough(c3, d4) == lineThrough(a1, h8) && std::popcount(lineThrough(a1, h8)) == 8, "the long diagonal");
    check(lineThrough(a1, c2) == 0, "no line through a1 and c2");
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

SearchResult searchDepth(const Position& p, int depth, bool shortcuts = true, bool guesses = false) {
    SearchLimits limits;
    limits.depth = depth;
    limits.shortcuts = shortcuts;
    limits.guesses = guesses;
    return search({p}, limits);
}

/// Whether the side to move can force checkmate within that many moves. Tries
/// everything, and shares no code with the AI, so it can check its answers.
bool canForceMate(const Position& p, int moves) {
    for (Move move : legalMoves(p)) {
        const Position next = p.after(move);
        const auto replies = legalMoves(next);
        if (replies.empty() && next.inCheck())
            return true;
        if (moves > 1 && !replies.empty() &&
            std::all_of(replies.begin(), replies.end(), [&](Move r) { return canForceMate(next.after(r), moves - 1); }))
            return true;
    }
    return false;
}

void testPuzzles() {
    struct Puzzle {
        std::string_view fen, best;
        int mate;
    };
    for (const auto& puzzle : std::vector<Puzzle>{
             {"6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1", "a1a8", 1},
             {"r3k3/8/8/8/8/8/5PPP/6K1 b - - 0 1", "a8a1", 1},
             {"kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1", "a1a6", 2},  // Paul Morphy's, with a rook sacrifice.
             {"r2qkb1r/pp2nppp/3p4/2pNN1B1/2BnP3/3P4/PPP2PPP/R2bK2R w KQkq - 1 1", "d5f6", 2},
             {"r5rk/5p1p/5R2/4B3/8/8/7P/7K w - - 0 1", "f6a6", 3},
             // These come out as mate in 2 if the table mixes up how far away a mate is.
             {"8/P1k5/8/3K4/8/1p6/6R1/8 w - - 0 1", "", 3},
             {"4R3/8/7k/7p/2K5/8/7R/8 w - - 0 1", "", 3},
             {"8/8/6R1/1R6/p4k2/2K5/8/8 w - - 0 1", "", 3},
         }) {
        const auto p = Position::fromFen(puzzle.fen);
        const std::string name(puzzle.fen);
        check(canForceMate(p, puzzle.mate), name + " should have a mate in " + std::to_string(puzzle.mate));
        check(puzzle.mate == 1 || !canForceMate(p, puzzle.mate - 1), name + " shouldn't have a faster mate");
        const auto result = searchDepth(p, 2 * puzzle.mate + 1);
        check(puzzle.best.empty() || result.best.toString() == puzzle.best, name + ": played " + result.best.toString());
        check(mateIn(result.score) == puzzle.mate, name + ": saw mate in " + std::to_string(mateIn(result.score)));
    }

    // The other side of the board: it knows when it's lost.
    const auto lost = Position::fromFen("r5rk/5p1p/R7/4B3/8/8/7P/7K b - - 1 1");
    check(mateIn(searchDepth(lost, 6).score) == -2, "should see it's being mated in 2");

    const auto free = Position::fromFen("4k3/8/8/3q4/4P3/8/8/4K3 w - - 0 1");
    check(searchDepth(free, 1).best.toString() == "e4d5", "should take a queen that's free");
    // The pawn is protected. Judged right after the capture, it would look like a free pawn.
    const auto bait = Position::fromFen("4k3/2p5/3p4/8/8/8/8/3QK3 w - - 0 1");
    check(searchDepth(bait, 1).best.toString() != "d1d6", "shouldn't trade its queen for a protected pawn");
    const auto promote = searchDepth(Position::fromFen("8/4P1k1/8/8/8/8/8/4K3 w - - 0 1"), 2);
    check(promote.best.toString() == "e7e8q", "should promote to a queen");
}

/// Skipping lines must be free: same move, score and line as trying everything.
void testShortcuts() {
    struct Case { std::string_view fen; int depth; };
    for (const auto& [fen, deepest] : std::vector<Case>{
             {StartFen, 2},  // Deeper, or in busier positions, trying everything takes forever.
             {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 4},
             {"4k3/pp3ppp/2n5/3p4/3P4/2N2N2/PP3PPP/4K3 b - - 0 1", 3},
             {"r5rk/5p1p/5R2/4B3/8/8/7P/7K w - - 0 1", 3},
             {"8/P5k1/8/8/8/8/1p4K1/8 w - - 0 1", 4},
         }) {
        const auto p = Position::fromFen(fen);
        std::uint64_t with = 0, without = 0;
        for (int depth = 1; depth <= deepest; depth++) {
            const auto fast = searchDepth(p, depth), full = searchDepth(p, depth, false);
            check(fast.score == full.score && fast.line == full.line,
                  "the shortcuts changed the answer at depth " + std::to_string(depth) + " in " + p.toFen() + ": " +
                      fast.best.toString() + " " + std::to_string(fast.score) + ", not " + full.best.toString() + " " +
                      std::to_string(full.score));
            with = fast.positions;
            without = full.positions;
        }
        std::cout << "depth " << deepest << ": " << with << " positions instead of " << without << " (" << without / with << "x fewer)\n";
    }
}

/// Guesses may change the answer, so these are about not missing anything big.
void testGuesses() {
    const auto start = Position::fromFen(StartFen);
    const auto passed = start.afterPassing();
    check(passed.sideToMove() == Black && passed.pieces(White) == start.pieces(White), "passing only changes whose turn it is");
    check(passed.key() == Position::fromFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR b KQkq - 0 1").key(), "passing changes the key");
    check(Position::fromFen("4k3/8/8/8/3pP3/8/8/4K3 b - e3 0 1").afterPassing().enPassant() == NoSquare,
          "en passant is gone after passing");

    // Mates, looking a little deeper than they need.
    for (const auto& [fen, mate] : std::vector<std::pair<std::string_view, int>>{
             {"kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1", 2},
             {"r2qkb1r/pp2nppp/3p4/2pNN1B1/2BnP3/3P4/PPP2PPP/R2bK2R w KQkq - 1 1", 2},
             {"r5rk/5p1p/5R2/4B3/8/8/7P/7K w - - 0 1", 3},
         })
        check(mateIn(searchDepth(Position::fromFen(fen), 2 * mate + 2, true, true).score) == mate,
              "guessing missed a mate: " + std::string(fen));

    // Whoever has to move here loses a pawn. Believing that passing is fine
    // would get the score wrong.
    for (const std::string_view fen : {"8/8/8/3Kp3/4P3/5k2/8/8 b - - 0 1", "8/8/8/3Kp3/4Pk2/8/8/8 w - - 0 1"})
        for (int depth = 1; depth <= 13; depth++) {
            const auto p = Position::fromFen(fen);
            check(searchDepth(p, depth, true, true).score == searchDepth(p, depth).score,
                  "having to move hurts, but it missed that at depth " + std::to_string(depth) + " in " + std::string(fen));
        }

    // Looking just as deep must take far fewer positions, or it isn't worth the risk.
    const auto p = Position::fromFen(Published[1].fen);
    const auto with = searchDepth(p, 7, true, true).positions, without = searchDepth(p, 7).positions;
    std::cout << "depth 7: " << with << " positions with guesses, " << without << " without\n";
    check(with * 2 < without, "guesses should save more than half the positions");
}

/// Scores at depth 5 from part 2's engine, which had no table and tried every
/// move to see if it was legal. Being faster mustn't change them.
const std::vector<std::pair<std::string_view, int>> ScoresBefore = {
    {"2b3r1/r1b1n2p/p3pkp1/Pqp5/B5P1/1PNP2N1/Q1P2P1P/R1BK1R2 b - - 2 29", -442},
    {"1rb2knr/1pp5/3p3b/2P2pp1/p2p1PP1/PP1P4/4P3/RN1QKBNR b Q - 1 18", -804},
    {"5knq/5b2/7p/P5pP/P1P1R3/3N1p1K/3R4/B7 w - - 0 60", 1033},
    {"8/4p3/2n1P2p/pk1n3p/4K1PP/p4P2/4Nb2/3r1R2 b - - 2 59", 1198},
    {"2b4r/7k/5q2/p1p5/6P1/pP2P3/7N/3R2K1 b - - 1 50", 1312},
    {"5n2/r3k3/pPp5/p1Ppp1P1/3P2p1/4RB2/1P2R2K/8 w - - 5 51", 1434},
    {"rnbqkbnr/ppppp1pp/5p2/8/6P1/5P2/PPPPP2P/RNBQKBNR b KQkq - 0 2", 55},
    {"r1b1q3/2n3p1/3k2P1/1pp1p2B/1P1PPpP1/B2R2Qp/N2P3P/1R3K2 w - - 1 45", 1081},
    {"b1rk4/5qb1/4p1p1/1ppp3p/r4R1P/P1Pn1NPR/4Q1B1/1N3K2 b - - 1 44", 448},
    {"r1b1kb1r/1pnq1pp1/p4n2/2pp2Np/P3p2P/1PPP4/2Q1PPPR/RNB1KB2 b kq - 1 11", 145},
    {"7R/1b1B1k2/1r1pN1pb/p7/8/NpPK4/2RP2p1/2BQ4 b - - 2 43", -1285},
    {"1n3bnr/2p1kp2/r2p1q2/pp2Pb1p/P1P3p1/1P1PK3/Q3P1PP/RNB2BR1 b - - 1 15", 430},
    {"1kb2r2/1r1qn1bP/1ppppp2/8/1p4PP/NP2PQ2/P2P4/1R2KRN1 w - - 5 32", -270},
    {"4k3/r3b2r/2b1n2B/3p1p2/3p3P/P2B2P1/R1P3PR/3QK3 b - - 0 44", -415},
    {"8/6b1/3rp1P1/pNk1n1p1/P1P5/5B2/KB3P2/1R4N1 b - - 6 55", -636},
};

void testScoresBefore() {
    for (const auto& [fen, score] : ScoresBefore) {
        const int now = searchDepth(Position::fromFen(fen), 5).score;
        check(now == score, std::string(fen) + ": " + std::to_string(now) + ", used to be " + std::to_string(score));
    }
}

void testTable() {
    using Table = TranspositionTable;
    Table table(1);
    check(table.find(0) == nullptr, "a new table knows nothing, even about key 0");
    table.store({42, 7, {}, 3, Table::Bound::Exact});
    check(table.find(42) && table.find(42)->score == 7, "remembers a position");
    check(table.find(42 + (std::uint64_t{1} << 40)) == nullptr, "doesn't mix up positions that share a place");

    // Mate scores count from the position, so they must survive being
    // remembered, and searching again, one move later in the game.
    Table shared(16);
    SearchLimits limits;
    limits.depth = 6;
    Game game(Position::fromFen("r5rk/5p1p/5R2/4B3/8/8/7P/7K w - - 0 1"));
    for (int expected : {3, -2, 2, -1, 1}) {
        const auto result = search(game.history(), limits, {}, &shared);
        check(mateIn(result.score) == expected, "with a shared table: saw mate in " + std::to_string(mateIn(result.score)) +
                                                    ", not " + std::to_string(expected));
        game.play(result.best);
    }
    check(game.state() == GameState::Checkmate, "should finish the mate with a shared table");
}

void testEvaluation() {
    check(evaluate(Position::fromFen(StartFen)) == 0, "the start is equal");
    // The same position with the colors swapped must get the same score.
    const auto white = Position::fromFen("r1bqk2r/ppp2ppp/2n5/3p4/3P4/5N2/PPP2PPP/R1BQ1RK1 w kq - 0 1");
    const auto black = Position::fromFen("r1bq1rk1/ppp2ppp/5n2/3p4/3P4/2N5/PPP2PPP/R1BQK2R b KQ - 0 1");
    check(evaluate(white) == evaluate(black), "both colors should be judged alike");
    check(evaluate(Position::fromFen("4k3/8/8/8/8/8/8/Q3K3 w - - 0 1")) > 800, "a queen up is good");
    check(evaluate(Position::fromFen("4k3/8/8/8/8/8/8/Q3K3 b - - 0 1")) < -800, "a queen down is bad");
}

void testDraws() {
    Game game;
    for (std::string_view move : {"g1f3", "g8f6", "f3g1", "f6g8", "g1f3", "g8f6", "f3g1"})
        game.play(*game.findMove(move));
    check(game.state() == GameState::Playing, "the position has only come up twice so far");
    game.play(*game.findMove("f6g8"));
    check(game.state() == GameState::Repetition, "three times is a draw");
    check(game.undo() && game.state() == GameState::Playing, "undo takes the draw back");

    const auto stateOf = [](std::string_view fen) { return Game(Position::fromFen(fen)).state(); };
    check(stateOf("4k3/8/8/8/8/8/8/R3K3 w - - 100 90") == GameState::FiftyMoves, "50 moves each is a draw");
    check(stateOf("R3k3/8/4K3/8/8/8/8/8 b - - 100 90") == GameState::Checkmate, "checkmate on the last move still wins");
    check(stateOf("4k3/8/8/8/8/8/8/2B1K3 w - - 0 1") == GameState::InsufficientMaterial, "a bishop can't win alone");
    check(stateOf("4k3/7p/8/8/8/8/8/4K3 w - - 0 1") == GameState::Playing, "a pawn can become a queen");
    check(stateOf("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1") == GameState::Stalemate, "stalemate");

    // Well behind, White saves the game by giving check forever: e8, h5, e8...
    const auto perpetual = Position::fromFen("6k1/6p1/8/7Q/8/8/rq3PPP/6K1 w - - 0 1");
    check(evaluate(perpetual) < -200, "White is well behind");
    check(searchDepth(perpetual, 4).score == 0, "White should find the draw by repetition");
}

void testTimeLimit() {
    for (int limit : {50, 300}) {
        SearchLimits limits;
        limits.time = std::chrono::milliseconds(limit);
        const auto start = std::chrono::steady_clock::now();
        const auto result = search({Position::fromFen(Published[1].fen)}, limits);
        const auto took = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
        check(took.count() < limit + 500, "took " + std::to_string(took.count()) + " ms instead of " + std::to_string(limit));
        check(canPlay(Position::fromFen(Published[1].fen), result.best.toString()), "out of time, but still a legal move");
    }
}

std::string talk(const std::string& input) {
    std::istringstream in(input);
    std::ostringstream out;
    runUci(in, out);
    return out.str();
}

void testUci() {
    const auto has = [](const std::string& text, std::string_view part) { return text.find(part) != std::string::npos; };

    const auto hello = talk("uci\nisready\nquit\n");
    check(has(hello, "id name ") && has(hello, "uciok\n") && has(hello, "readyok\n"), "should introduce itself: " + hello);

    check(has(talk("position fen 6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1\ngo depth 3\n"), "score mate 1 "), "should see mate in 1");
    check(has(talk("position startpos moves f2f3 e7e5 g2g4\ngo depth 2\n"), "bestmove d8h4\n"), "should follow the moves");
    check(has(talk("position fen 6k1/5ppp/8/8/8/8/8/R3K3 b - - 0 1 moves h7h6\ngo depth 3\n"), "bestmove a1a8\n") == false,
          "h6 gives the king room, so a1a8 isn't mate any more");
    check(has(talk("position fen 7k/5Q2/6K1/8/8/8/8/8 b - - 0 1\ngo depth 3\n"), "bestmove 0000\n"), "no move in a stalemate");

    const auto illegal = talk("position startpos moves e2e4\nposition startpos moves e2e5\ngo depth 1\n");
    check(has(illegal, "illegal move e2e5") && has(illegal, "bestmove "), "an illegal move is reported, not a crash");
    check(has(talk("position fen nonsense\nblah\n\ngo\nisready\n"), "readyok"), "nonsense is survived");
    check(has(talk("setoption name Hash value 1\nposition startpos\ngo depth 4\n"), "bestmove "), "Hash can be set");

    const auto stopped = talk("position startpos\ngo infinite\nisready\nstop\ngo movetime 30\n");
    check(has(stopped, "readyok"), "answers while it thinks");
    check(stopped.find("bestmove") != stopped.rfind("bestmove"), "one move after stop, one after movetime");
}

void testThinkingTime() {
    check(thinkingTime(60000, 0, 0) > 1500 && thinkingTime(60000, 0, 0) < 2500, "about a thirtieth of the clock");
    check(thinkingTime(60000, 1000, 0) > thinkingTime(60000, 0, 0), "an increment allows more");
    check(thinkingTime(10000, 0, 1) > 9000, "the last move before a refill may use nearly all of it");
    for (int remaining : {0, 1, 40, 60, 100, 1000, 60000})
        for (int increment : {0, 100, 10000})
            for (int movesToGo : {0, 1, 2, 40}) {
                const int time = thinkingTime(remaining, increment, movesToGo);
                check(time >= 1 && (time < remaining || remaining <= 51),
                      "would run out of time: " + std::to_string(time) + " of " + std::to_string(remaining));
            }
}

/// The AI against someone who plays any legal move, which it must always beat.
void testAgainstRandom() {
    std::mt19937 random(2026);
    int wins = 0, halfMoves = 0;
    for (int number = 0; number < 10; number++) {
        Game game;
        const Color ai = number % 2 == 0 ? White : Black;
        while (game.state() == GameState::Playing) {
            const auto moves = legalMoves(game.position());
            Move move = moves.begin()[random() % moves.size()];
            if (game.position().sideToMove() == ai) {
                SearchLimits limits;
                limits.depth = 3;
                move = search(game.history(), limits).best;
                check(game.findMove(move.toString()).has_value(), "the AI must play a legal move");
            }
            game.play(move);
            halfMoves++;
        }
        wins += game.state() == GameState::Checkmate && game.position().sideToMove() != ai;
    }
    std::cout << "against random moves: " << wins << " wins in 10 games, " << halfMoves / 20 << " moves on average\n";
    check(wins == 10, "should beat random moves every time");
}

/// Winning endgames, played out against itself: it must finish the job, not wander.
/// With guesses it needs to look one deeper, which is still less work.
void testEndgames(int depth, bool guesses) {
    for (std::string_view fen : {"4k3/8/8/8/8/8/8/Q3K3 w - - 0 1", "8/8/3k4/8/8/8/8/R3K3 w - - 0 1",
                                 "r3k3/8/8/3K4/8/8/8/8 b - - 0 1", "4k3/8/8/8/8/8/4P3/4K2R w K - 0 1",
                                 "8/8/3k4/8/8/8/8/2B1KB2 w - - 0 1", "8/8/8/3k4/8/8/8/K1B2B2 w - - 0 1",
                                 "2b1kb2/8/8/8/3K4/8/8/8 b - - 0 1"}) {
        Game game(Position::fromFen(fen));
        const Color winner = game.position().sideToMove();
        while (game.state() == GameState::Playing) {
            SearchLimits limits;
            limits.depth = depth;
            limits.guesses = guesses;
            game.play(search(game.history(), limits).best);
        }
        check(game.state() == GameState::Checkmate && game.position().sideToMove() != winner,
              "should win " + std::string(fen) + ", ended at " + game.position().toFen());
        std::cout << fen << ": over after " << game.history().size() / 2 << " moves\n";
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
        testLines();
        testKeys();
        testRandomGames();
    } else if (which == "search") {
        testEvaluation();
        testPuzzles();
        testShortcuts();
        testGuesses();
        testTable();
        testScoresBefore();
        testDraws();
        testTimeLimit();
    } else if (which == "uci") {
        testUci();
        testThinkingTime();
    } else if (which == "games") {
        testAgainstRandom();
        testEndgames(5, false);
        testEndgames(6, true);
    } else if (which == "perft" || which == "deep") {
        testPerft(which == "deep");
    } else {
        std::cerr << "Usage: chess-tests rules|perft|search|uci|games|deep\n";
        return 2;
    }
    std::cout << (failures == 0 ? "All good.\n" : std::to_string(failures) + " failed.\n");
    return failures == 0 ? 0 : 1;
}
