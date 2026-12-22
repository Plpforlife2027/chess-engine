#include "search.hpp"

#include <algorithm>
#include <cstdlib>

#include "evaluate.hpp"

namespace chess {

namespace {

constexpr int Infinite = MateScore + 1;

struct OutOfTime {};

class Searcher {
public:
    Searcher(const std::vector<Position>& history, const SearchLimits& limits)
        : path_(history), limits_(limits), start_(Clock::now()) {}

    SearchResult run(const std::function<void(const SearchResult&)>& onDepth) {
        SearchResult result;
        // One move deeper each time. It costs little, since the last depth is
        // most of the work, and it means there's always an answer when time
        // runs out. The best line so far is also tried first at the next
        // depth, which lets alpha-beta skip much more.
        for (int depth = 1; depth <= limits_.depth; depth++) {
            depth_ = depth;
            std::vector<Move> line;
            int score = 0;
            const std::size_t pathLength = path_.size();
            try {
                score = negamax(depth, 0, -Infinite, Infinite, true, line);
            } catch (const OutOfTime&) {
                path_.erase(path_.begin() + static_cast<std::ptrdiff_t>(pathLength), path_.end());
                break;
            }
            result = {line.front(), score, depth, positions_, line};
            bestLine_ = line;
            if (onDepth)
                onDepth(result);
            if (mateIn(score) != 0 && std::abs(mateIn(score)) * 2 <= depth)
                break;  // Looking further can't find a faster mate.
        }
        result.positions = positions_;
        return result;
    }

private:
    using Clock = std::chrono::steady_clock;

    /// The best score the side to move can force, looking `depth` half-moves
    /// ahead. What's good for one side is equally bad for the other, so the
    /// opponent's best score, negated, is ours.
    ///
    /// Alpha is what we can already force elsewhere, beta what the opponent
    /// can. Once a move scores beta or more, the opponent will never let us
    /// get here, so the other moves don't matter.
    int negamax(int depth, int ply, int alpha, int beta, bool onBestLine, std::vector<Move>& line) {
        if (depth == 0)
            return followCaptures(ply, alpha, beta);
        countPosition();
        line.clear();

        const Position position = path_.back();
        const MoveList moves = legalMoves(position);
        if (moves.empty())
            return position.inCheck() ? -MateScore + ply : 0;
        if (ply > 0 && isDraw(position))
            return 0;

        const bool follow = onBestLine && static_cast<std::size_t>(ply) < bestLine_.size();
        OrderedMoves ordered(position, moves, follow ? &bestLine_[static_cast<std::size_t>(ply)] : nullptr);

        int best = -Infinite;
        std::vector<Move> reply;
        for (std::size_t i = 0; i < moves.size(); i++) {
            const Move move = ordered.next();
            path_.push_back(position.after(move));
            const int score = -negamax(depth - 1, ply + 1, -beta, limits_.pruning ? -alpha : Infinite, follow && i == 0, reply);
            path_.pop_back();

            if (score > best) {
                best = score;
                line.assign(1, move);
                line.insert(line.end(), reply.begin(), reply.end());
            }
            alpha = std::max(alpha, score);
            if (limits_.pruning && alpha >= beta)
                break;
        }
        return best;
    }

    /// Judging a position in the middle of a trade is misleading: "I won a
    /// queen" looks great just before the queen is taken back. So keep going,
    /// with captures and promotions only, until things are quiet.
    int followCaptures(int ply, int alpha, int beta) {
        countPosition();
        const Position position = path_.back();
        const MoveList moves = legalMoves(position);
        const bool inCheck = position.inCheck();
        if (moves.empty())
            return inCheck ? -MateScore + ply : 0;
        if (isDraw(position))
            return 0;

        // Nobody has to capture, so the score is at least what it is now.
        // In check that isn't true: every way out must be tried.
        int best = -Infinite;
        if (!inCheck) {
            best = evaluate(position);
            alpha = std::max(alpha, best);
            if (limits_.pruning && alpha >= beta)
                return best;
        }

        OrderedMoves ordered(position, moves, nullptr);
        for (std::size_t i = 0; i < moves.size(); i++) {
            const Move move = ordered.next();
            if (!inCheck && !OrderedMoves::isCaptureOrPromotion(position, move))
                break;  // They come first, so only quiet moves are left.
            path_.push_back(position.after(move));
            const int score = -followCaptures(ply + 1, -beta, limits_.pruning ? -alpha : Infinite);
            path_.pop_back();
            best = std::max(best, score);
            alpha = std::max(alpha, score);
            if (limits_.pruning && alpha >= beta)
                break;
        }
        return best;
    }

    /// Hands out moves with the most promising first. The sooner a good one is
    /// tried, the more alpha-beta can skip.
    class OrderedMoves {
    public:
        OrderedMoves(const Position& position, const MoveList& moves, const Move* first) : size_(moves.size()) {
            std::size_t i = 0;
            for (Move move : moves) {
                moves_[i] = move;
                promise_[i] = first && move == *first ? 1'000'000 : promise(position, move);
                i++;
            }
        }

        Move next() {
            std::size_t best = given_;
            for (std::size_t i = given_ + 1; i < size_; i++)
                if (promise_[i] > promise_[best])
                    best = i;
            // Move the ones in between up by one, so equals stay in order.
            const Move move = moves_[best];
            const int promised = promise_[best];
            for (std::size_t i = best; i > given_; i--) {
                moves_[i] = moves_[i - 1];
                promise_[i] = promise_[i - 1];
            }
            moves_[given_] = move;
            promise_[given_] = promised;
            given_++;
            return move;
        }

        static bool isCaptureOrPromotion(const Position& position, Move move) { return promise(position, move) > 0; }

    private:
        /// Taking something valuable with something cheap is the best bet.
        static int promise(const Position& position, Move move) {
            const Color us = position.sideToMove();
            const PieceType piece = position.pieceOn(us, move.from);
            PieceType captured = position.pieceOn(~us, move.to);
            if (piece == Pawn && move.to == position.enPassant())
                captured = Pawn;
            int total = 0;
            if (captured != NoPiece)
                total += 10'000 + 10 * pieceValue(captured) - pieceValue(piece);
            if (move.promotion != NoPiece)
                total += 10'000 + pieceValue(move.promotion);
            return total;
        }

        std::array<Move, 256> moves_;
        std::array<int, 256> promise_;
        std::size_t size_;
        std::size_t given_ = 0;
    };

    /// One repetition already counts as a draw: if a side could do better, it
    /// would have the first time.
    bool isDraw(const Position& position) const {
        if (position.halfmoveClock() >= 100 || insufficientMaterial(position))
            return true;
        const std::size_t last = path_.size() - 1;
        const std::size_t back = std::min(last, static_cast<std::size_t>(position.halfmoveClock()));
        for (std::size_t i = 4; i <= back; i += 2)
            if (path_[last - i].samePlacement(position))
                return true;
        return false;
    }

    void countPosition() {
        positions_++;
        // Depth 1 always finishes, so there is always a move to play.
        if (depth_ > 1 && positions_ % 1024 == 0 && limits_.time != std::chrono::milliseconds::max() &&
            Clock::now() - start_ >= limits_.time)
            throw OutOfTime{};
    }

    std::vector<Position> path_;  // The game so far, then the moves being tried.
    SearchLimits limits_;
    Clock::time_point start_;
    std::vector<Move> bestLine_;
    std::uint64_t positions_ = 0;
    int depth_ = 0;
};

}  // namespace

int mateIn(int score) {
    const int halfMoves = MateScore - std::abs(score);
    if (halfMoves > 1000)
        return 0;
    return score > 0 ? (halfMoves + 1) / 2 : -(halfMoves / 2);
}

SearchResult search(const std::vector<Position>& history, const SearchLimits& limits,
                    const std::function<void(const SearchResult&)>& onDepth) {
    return Searcher(history, limits).run(onDepth);
}

}  // namespace chess
