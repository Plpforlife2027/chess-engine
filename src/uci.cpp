#include "uci.hpp"

#include <algorithm>
#include <atomic>
#include <exception>
#include <istream>
#include <memory>
#include <mutex>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>

#include "game.hpp"
#include "search.hpp"

namespace chess {

namespace {

constexpr int DefaultHash = 64, LargestHash = 4096;

class Uci {
public:
    Uci(std::istream& in, std::ostream& out) : in_(in), out_(out) {}
    ~Uci() { stopSearch(); }

    void run() {
        std::string line;
        while (std::getline(in_, line)) {
            std::istringstream words(line);
            std::string command;
            words >> command;
            if (command == "quit")
                return;
            try {
                handle(command, words);
            } catch (const std::exception& e) {
                send(std::string("info string ") + e.what());
            }
        }
        // The input ended without "quit", for example when testing by hand:
        // let a search that will end by itself finish.
        if (searching_.joinable() && endsByItself_)
            searching_.join();
    }

private:
    void handle(const std::string& command, std::istringstream& words) {
        if (command == "uci") {
            send("id name Lizardo Chess 1.1\nid author Benny Lizardo\noption name Hash type spin default " +
                 std::to_string(DefaultHash) + " min 1 max " + std::to_string(LargestHash) + "\nuciok");
        } else if (command == "isready") {
            send("readyok");  // Must also be answered during a search.
        } else if (command == "stop") {
            stopSearch();
        } else if (command == "ucinewgame") {
            stopSearch();
            table_ = std::make_unique<TranspositionTable>(hash_);
        } else if (command == "setoption") {
            stopSearch();
            setOption(words);
        } else if (command == "position") {
            stopSearch();
            setPosition(words);
        } else if (command == "go") {
            stopSearch();
            go(words);
        }
        // UCI says to ignore anything else.
    }

    void setOption(std::istringstream& words) {
        std::string name, option, value;
        int megabytes = 0;
        if (words >> name >> option >> value >> megabytes && option == "Hash" && value == "value") {
            hash_ = static_cast<std::size_t>(std::clamp(megabytes, 1, LargestHash));
            table_ = std::make_unique<TranspositionTable>(hash_);
        }
    }

    /// position startpos|fen ... [moves e2e4 e7e5 ...]
    void setPosition(std::istringstream& words) {
        std::string word, fen;
        words >> word;
        while (word != "moves" && !words.eof()) {
            if (word != "startpos" && word != "fen")
                fen += word + ' ';
            words >> word;
        }
        if (word != "moves" && word != "startpos" && word != "fen")
            fen += word;

        Game game(Position::fromFen(fen.empty() ? StartFen : std::string_view(fen)));
        while (words >> word) {
            const auto move = game.findMove(word);
            if (!move)
                throw std::invalid_argument("illegal move " + word);
            game.play(*move);
        }
        game_ = game;
    }

    void go(std::istringstream& words) {
        SearchLimits limits;
        int clock[2] = {-1, -1}, increment[2] = {0, 0}, movesToGo = 0;
        bool infinite = false, limited = false;
        std::string word;
        while (words >> word) {
            int number = 0;
            if (word == "infinite") {
                infinite = true;
                continue;
            }
            if (!(words >> number))
                break;
            limited |= word == "depth" || word == "movetime" || word == "wtime" || word == "btime";
            if (word == "depth") limits.depth = std::clamp(number, 1, MaxDepth);
            if (word == "movetime") limits.time = std::chrono::milliseconds(std::max(number, 1));
            if (word == "wtime") clock[White] = number;
            if (word == "btime") clock[Black] = number;
            if (word == "winc") increment[White] = number;
            if (word == "binc") increment[Black] = number;
            if (word == "movestogo") movesToGo = number;
        }
        infinite |= !limited;  // A plain "go" means the same.
        const Color us = game_.position().sideToMove();
        if (clock[us] >= 0 && !infinite)
            limits.time = std::chrono::milliseconds(thinkingTime(clock[us], increment[us], movesToGo));

        if (legalMoves(game_.position()).empty()) {
            send("bestmove 0000");
            return;
        }
        stop_ = false;
        limits.stop = &stop_;
        endsByItself_ = !infinite;
        searching_ = std::thread([this, limits, infinite] {
            const auto start = std::chrono::steady_clock::now();
            const auto result = search(game_.history(), limits, [&](const SearchResult& r) { report(r, start); }, table_.get());
            while (infinite && !stop_)  // It may only answer once it's told to stop.
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            send("bestmove " + result.best.toString());
        });
    }

    void report(const SearchResult& r, std::chrono::steady_clock::time_point start) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
        std::string text = "info depth " + std::to_string(r.depth) + " score ";
        const int mate = mateIn(r.score);
        text += mate != 0 ? "mate " + std::to_string(mate) : "cp " + std::to_string(r.score);
        text += " nodes " + std::to_string(r.positions) + " time " + std::to_string(elapsed) + " pv";
        for (Move move : r.line)
            text += ' ' + move.toString();
        send(text);
    }

    void stopSearch() {
        if (!searching_.joinable())
            return;
        stop_ = true;
        searching_.join();
    }

    void send(const std::string& text) {
        const std::lock_guard lock(sending_);  // The search writes from its own thread.
        out_ << text << std::endl;
    }

    std::istream& in_;
    std::ostream& out_;
    std::mutex sending_;
    Game game_;
    std::size_t hash_ = DefaultHash;
    std::unique_ptr<TranspositionTable> table_ = std::make_unique<TranspositionTable>(DefaultHash);
    std::atomic<bool> stop_{false};
    bool endsByItself_ = true;
    std::thread searching_;
};

}  // namespace

int thinkingTime(int remaining, int increment, int movesToGo) {
    // Keep a little back: running out of time loses the game, and the other
    // program needs a moment to receive the move.
    constexpr int reserve = 50;
    const int usable = std::max(remaining - reserve, 1);
    const int moves = movesToGo > 0 ? std::min(movesToGo, 30) : 30;
    // Never more than half, unless this is the last move before the clock is refilled.
    const int most = movesToGo == 1 ? usable : std::max(usable / 2, 1);
    return std::clamp(usable / moves + increment * 3 / 4, 1, most);
}

void runUci(std::istream& in, std::ostream& out) { Uci(in, out).run(); }

}  // namespace chess
