// chess-tests rules    the special rules, one by one
// chess-tests perft    counts moves in six positions, against published numbers
// chess-tests search   the AI: puzzles, pruning, draws, time limit
// chess-tests games    the AI plays whole games
// chess-tests deep     the same, one or two moves deeper (about 1.5 billion)

#include <algorithm>
#include <chrono>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "evaluate.hpp"
#include "game.hpp"
#include "movegen.hpp"
#include "perft.hpp"
#include "search.hpp"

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

SearchResult searchDepth(const Position& p, int depth, bool pruning = true) {
    SearchLimits limits;
    limits.depth = depth;
    limits.pruning = pruning;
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
         }) {
        const auto p = Position::fromFen(puzzle.fen);
        const std::string name(puzzle.fen);
        check(canForceMate(p, puzzle.mate), name + " should have a mate in " + std::to_string(puzzle.mate));
        check(puzzle.mate == 1 || !canForceMate(p, puzzle.mate - 1), name + " shouldn't have a faster mate");
        const auto result = searchDepth(p, 2 * puzzle.mate);
        check(result.best.toString() == puzzle.best, name + ": played " + result.best.toString());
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
void testPruning() {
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
                  "pruning changed the answer at depth " + std::to_string(depth) + " in " + p.toFen() + ": " +
                      fast.best.toString() + " " + std::to_string(fast.score) + ", not " + full.best.toString() + " " +
                      std::to_string(full.score));
            with = fast.positions;
            without = full.positions;
        }
        std::cout << "depth " << deepest << ": " << with << " positions instead of " << without << " (" << without / with << "x fewer)\n";
    }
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
        check(took.count() < limit + 100, "took " + std::to_string(took.count()) + " ms instead of " + std::to_string(limit));
        check(canPlay(Position::fromFen(Published[1].fen), result.best.toString()), "out of time, but still a legal move");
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
void testEndgames() {
    for (std::string_view fen : {"4k3/8/8/8/8/8/8/Q3K3 w - - 0 1", "8/8/3k4/8/8/8/8/R3K3 w - - 0 1",
                                 "r3k3/8/8/3K4/8/8/8/8 b - - 0 1", "4k3/8/8/8/8/8/4P3/4K2R w K - 0 1",
                                 "8/8/3k4/8/8/8/8/2B1KB2 w - - 0 1", "8/8/8/3k4/8/8/8/K1B2B2 w - - 0 1",
                                 "2b1kb2/8/8/8/3K4/8/8/8 b - - 0 1"}) {
        Game game(Position::fromFen(fen));
        const Color winner = game.position().sideToMove();
        while (game.state() == GameState::Playing) {
            SearchLimits limits;
            limits.depth = 5;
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
    } else if (which == "search") {
        testEvaluation();
        testPuzzles();
        testPruning();
        testDraws();
        testTimeLimit();
    } else if (which == "games") {
        testAgainstRandom();
        testEndgames();
    } else if (which == "perft" || which == "deep") {
        testPerft(which == "deep");
    } else {
        std::cerr << "Usage: chess-tests rules|perft|search|games|deep\n";
        return 2;
    }
    std::cout << (failures == 0 ? "All good.\n" : std::to_string(failures) + " failed.\n");
    return failures == 0 ? 0 : 1;
}
