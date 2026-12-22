#include <charconv>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "movegen.hpp"
#include "perft.hpp"

// chess-cli moves [FEN]          shows the board and every legal move
// chess-cli perft DEPTH [FEN]    counts the ways the next moves can go, per first move

namespace {

constexpr const char* Usage = "Usage: chess-cli moves [FEN] | chess-cli perft DEPTH [FEN]\n";

chess::Position readPosition(const std::vector<std::string>& args, std::size_t first) {
    std::string fen;  // Its parts may arrive as separate arguments.
    for (std::size_t i = first; i < args.size(); i++)
        fen += args[i] + ' ';
    return chess::Position::fromFen(fen.empty() ? chess::StartFen : std::string_view(fen));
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
        if (!args.empty() && args[0] == "moves")
            return showMoves(readPosition(args, 1));
        if (args.size() >= 2 && args[0] == "perft") {
            int depth = 0;
            auto [end, error] = std::from_chars(args[1].data(), args[1].data() + args[1].size(), depth);
            if (error == std::errc{} && end == args[1].data() + args[1].size() && depth >= 1 && depth <= 12)
                return runPerft(readPosition(args, 2), depth);
        }
    } catch (const std::invalid_argument& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    std::cerr << Usage;
    return 1;
}
