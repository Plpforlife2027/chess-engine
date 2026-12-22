#include <charconv>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "movegen.hpp"
#include "perft.hpp"
#include "play.hpp"
#include "search.hpp"
#include "uci.hpp"

// chess-cli                      speaks UCI, for chess programs (also: chess-cli uci)
// chess-cli play [white|black] [SECONDS]    play against it; SECONDS is its time per move
// chess-cli best SECONDS [FEN]   the best move it finds in that time
// chess-cli moves [FEN]          shows the board and every legal move
// chess-cli perft DEPTH [FEN]    counts the ways the next moves can go, per first move

namespace {

constexpr const char* Usage =
    "Usage: chess-cli [uci]\n"
    "       chess-cli play [white|black] [SECONDS]\n"
    "       chess-cli best SECONDS [FEN]\n"
    "       chess-cli moves [FEN]\n"
    "       chess-cli perft DEPTH [FEN]\n";

chess::Position readPosition(const std::vector<std::string>& args, std::size_t first) {
    std::string fen;  // Its parts may arrive as separate arguments.
    for (std::size_t i = first; i < args.size(); i++)
        fen += args[i] + ' ';
    return chess::Position::fromFen(fen.empty() ? chess::StartFen : std::string_view(fen));
}

/// A whole number from smallest to largest, or -1.
int readNumber(const std::string& text, int smallest, int largest) {
    int value = 0;
    auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    return error == std::errc{} && end == text.data() + text.size() && value >= smallest && value <= largest ? value : -1;
}

int showBest(const chess::Position& position, int seconds) {
    if (chess::legalMoves(position).empty()) {
        std::cout << (position.inCheck() ? "Checkmate" : "Stalemate") << ": there is no move to find.\n";
        return 0;
    }
    chess::SearchLimits limits;
    limits.time = std::chrono::seconds(seconds);
    chess::TranspositionTable table(256);
    const auto start = std::chrono::steady_clock::now();
    const auto result = chess::search({position}, limits, [&](const chess::SearchResult& r) {
        const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
        std::cout << "depth " << r.depth << "  score ";
        if (const int mate = chess::mateIn(r.score); mate != 0)
            std::cout << (mate > 0 ? "mate in " : "mated in ") << (mate > 0 ? mate : -mate);
        else
            std::cout << r.score;
        std::cout << "  positions " << r.positions << "  " << elapsed.count() << " s ";
        for (chess::Move move : r.line)
            std::cout << ' ' << move.toString();
        std::cout << std::endl;
    }, &table);
    std::cout << "Best move: " << result.best.toString() << '\n';
    return 0;
}

int showMoves(const chess::Position& position) {
    const auto moves = chess::legalMoves(position);
    std::cout << position.toString() << '\n' << (position.sideToMove() == chess::White ? "White" : "Black");
    if (moves.empty()) {
        std::cout << (position.inCheck() ? " is checkmated.\n" : " has no legal moves: stalemate.\n");
        return 0;
    }
    std::cout << " to move" << (position.inCheck() ? ", in check" : "") << ". " << moves.size() << " legal moves:";
    for (chess::Move move : moves)
        std::cout << ' ' << move.toString();
    std::cout << '\n';
    return 0;
}

int runPerft(const chess::Position& position, int depth) {
    const auto start = std::chrono::steady_clock::now();
    std::uint64_t total = 0;
    for (chess::Move move : chess::legalMoves(position)) {
        const std::uint64_t count = chess::perft(position.after(move), depth - 1);
        std::cout << move.toString() << ": " << count << '\n';
        total += count;
    }
    const std::chrono::duration<double> seconds = std::chrono::steady_clock::now() - start;
    std::cout << "\nTotal: " << total << " in " << seconds.count() << " s ("
              << static_cast<double>(total) / seconds.count() / 1e6 << " million/s)\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    const std::vector<std::string> args(argv + 1, argv + argc);
    try {
        if (args.empty() || (args.size() == 1 && args[0] == "uci")) {
            chess::runUci(std::cin, std::cout);
            return 0;
        }
        if (!args.empty() && args[0] == "moves")
            return showMoves(readPosition(args, 1));
        if (args.size() >= 2 && args[0] == "perft") {
            if (const int depth = readNumber(args[1], 1, 12); depth > 0)
                return runPerft(readPosition(args, 2), depth);
        }
        if (args.size() >= 2 && args[0] == "best") {
            if (const int seconds = readNumber(args[1], 1, 3600); seconds > 0)
                return showBest(readPosition(args, 2), seconds);
        }
        if (!args.empty() && args.size() <= 3 && args[0] == "play") {
            const std::string side = args.size() > 1 ? args[1] : "white";
            const int seconds = args.size() > 2 ? readNumber(args[2], 1, 3600) : 3;
            if ((side == "white" || side == "black") && seconds > 0) {
                chess::playInTerminal(side == "white" ? chess::White : chess::Black, std::chrono::seconds(seconds));
                return 0;
            }
        }
    } catch (const std::invalid_argument& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    std::cerr << Usage;
    return 1;
}
