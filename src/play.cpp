#include "play.hpp"

#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

#include "game.hpp"
#include "search.hpp"

namespace chess {

namespace {

constexpr const char* Help =
    "Type a move as from-square, to-square: e2e4. Castle by moving the king: e1g1.\n"
    "Promote by adding the piece: e7e8q. Or type: moves, undo, help, quit.\n";

std::string describe(int score) {
    if (const int mate = mateIn(score); mate != 0)
        return mate > 0 ? "I see checkmate in " + std::to_string(mate) : "I'm getting checkmated in " + std::to_string(-mate);
    std::string text = score >= 0 ? "+" : "-";
    const int size = std::abs(score);
    return text + std::to_string(size / 100) + "." + std::to_string(size % 100 / 10) + " pawns for me";
}

std::string describe(GameState state, Color toMove, Color human) {
    switch (state) {
        case GameState::Checkmate: return toMove == human ? "Checkmate. I win!" : "Checkmate. You win!";
        case GameState::Stalemate: return "Stalemate: a draw.";
        case GameState::Repetition: return "The same position three times: a draw.";
        case GameState::FiftyMoves: return "50 moves without a capture or pawn move: a draw.";
        case GameState::InsufficientMaterial: return "Nobody has enough pieces left to win: a draw.";
        case GameState::Playing: break;
    }
    return "";
}

void computerMoves(Game& game, std::chrono::milliseconds time, TranspositionTable& table) {
    std::cout << "Thinking..." << std::endl;
    SearchLimits limits;
    limits.time = time;
    const SearchResult result = search(game.history(), limits, {}, &table);
    game.play(result.best);
    std::cout << "I play " << result.best.toString() << "  (" << describe(result.score) << "; looked " << result.depth
              << " deep, " << std::fixed << std::setprecision(1) << static_cast<double>(result.positions) / 1e6
              << " million positions)\n";
}

/// Reads until the person has moved or taken a move back. False if they quit.
bool humanMoves(Game& game) {
    std::string text;
    while (true) {
        std::cout << "Your move: " << std::flush;
        if (!(std::cin >> text) || text == "quit")
            return false;
        if (text == "help") {
            std::cout << Help;
        } else if (text == "moves") {
            for (Move move : legalMoves(game.position()))
                std::cout << move.toString() << ' ';
            std::cout << '\n';
        } else if (text == "undo") {
            if (game.history().size() < 3) {  // Your move and the reply go together.
                std::cout << "There's nothing to take back.\n";
                continue;
            }
            game.undo();
            game.undo();
            return true;
        } else if (const auto move = game.findMove(text)) {
            game.play(*move);
            return true;
        } else if (game.findMove(text + "q")) {
            std::cout << "Promote to what? Add q, r, b or n: " << text << "q\n";
        } else {
            std::cout << "That isn't a legal move. Type moves to see them all, or help.\n";
        }
    }
}

}  // namespace

void playInTerminal(Color human, std::chrono::milliseconds timePerMove) {
    Game game;
    TranspositionTable table(256);
    std::cout << "You are " << (human == White ? "White (capital letters)" : "Black (small letters)") << ".\n" << Help;
    while (game.state() == GameState::Playing) {
        std::cout << '\n' << game.position().toString() << (game.position().inCheck() ? "Check!\n" : "") << '\n';
        if (game.position().sideToMove() != human)
            computerMoves(game, timePerMove, table);
        else if (!humanMoves(game))
            return;
    }
    std::cout << '\n' << game.position().toString() << '\n' << describe(game.state(), game.position().sideToMove(), human) << '\n';
}

}  // namespace chess
