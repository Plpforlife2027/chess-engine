#include "search.hpp"

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <optional>
#include <utility>

#include "evaluate.hpp"

namespace chess {

namespace {

constexpr int Infinite = MateScore + 1;

struct OutOfTime {};

class Searcher {
public:
    Searcher(const std::vector<Position>& history, const SearchLimits& limits, TranspositionTable& table)
        : root_(history.back()), limits_(limits), table_(table), start_(Clock::now()) {
        for (const Position& position : history)
            keys_.push_back(position.key());
    }

    SearchResult run(const std::function<void(const SearchResult&)>& onDepth) {
        SearchResult result;
        // One move deeper each time. It costs little, since the last depth is
        // most of the work, and it means there's always an answer when time
        // runs out. What was learned also makes the next depth faster.
        for (depth_ = 1; depth_ <= limits_.depth; depth_++) {
            std::vector<Move> line;
            int score = 0;
            try {
                score = negamax(root_, depth_, 0, -Infinite, Infinite, line);
            } catch (const OutOfTime&) {
                break;
            }
            result = {line.front(), score, depth_, positions_, line};
            if (onDepth)
                onDepth(result);
            if (mateIn(score) != 0 && std::abs(mateIn(score)) * 2 <= depth_)
                break;  // Looking further can't find a faster mate.
        }
        result.positions = positions_;
        return result;
    }

private:
    using Clock = std::chrono::steady_clock;
    using Bound = TranspositionTable::Bound;

    /// The best score the side to move can force, looking depth half-moves
    /// ahead. What's good for one side is equally bad for the other, so the
    /// opponent's best score, negated, is ours.
    ///
    /// Alpha is what we can already force elsewhere, beta what the opponent
    /// can. Once a move scores beta or more, the opponent will never let us
    /// get here, so the other moves don't matter.
    int negamax(const Position& position, int depth, int ply, int alpha, int beta, std::vector<Move>& line,
                bool mayPass = true) {
        line.clear();
        if (ply > 0 && (isRepetition(position) || insufficientMaterial(position)))
            return 0;
        if (depth == 0)
            return followCaptures(position, ply, alpha, beta);
        countPosition();

        const MoveList moves = legalMoves(position);
        if (moves.empty())
            return position.inCheck() ? -MateScore + ply : 0;
        if (ply > 0 && position.halfmoveClock() >= 100)
            return 0;

        // With only one number between alpha and beta, the question is just
        // "better or not?", and what we remember may already answer it.
        const bool yesOrNo = beta - alpha == 1;
        std::optional<Move> remembered;
        if (limits_.shortcuts) {
            if (const auto* known = table_.find(position.key())) {
                remembered = known->best;
                const int score = fromTable(known->score, ply);
                if (yesOrNo && known->depth == depth &&
                    (known->bound == Bound::Exact || (known->bound == Bound::AtLeast && score >= beta) ||
                     (known->bound == Bound::AtMost && score <= alpha)))
                    return score;
            }
        }

        const bool guessing = limits_.shortcuts && limits_.guesses;
        const bool inCheck = guessing && position.inCheck();
        if (guessing && mayPass && yesOrNo && !inCheck && passingIsEnough(position, depth, ply, beta))
            return beta;

        const int alphaBefore = alpha;
        int best = -Infinite;
        Move bestMove;
        std::vector<Move> reply;
        OrderedMoves ordered(moves, [&](Move move) { return promise(position, move, ply, remembered); });
        for (std::size_t i = 0; i < moves.size(); i++) {
            const Move move = ordered.next();
            const Position next = position.after(move);
            keys_.push_back(next.key());
            int score = 0;
            // The first move is usually the best. So for the others, only ask
            // whether they're better, which is quicker to answer, and find out
            // by how much only if they are ("principal variation search").
            const bool askFirst = limits_.shortcuts && i > 0;
            if (askFirst) {
                // Moves far down the list rarely turn out best, so look less far.
                const int less = guessing && !inCheck ? lookLess(position, move, next, depth, i) : 0;
                score = -negamax(next, depth - 1 - less, ply + 1, -alpha - 1, -alpha, reply);
                if (less > 0 && score > alpha)  // A surprise: now look properly.
                    score = -negamax(next, depth - 1, ply + 1, -alpha - 1, -alpha, reply);
            }
            if (!askFirst || (score > alpha && score < beta))
                score = -negamax(next, depth - 1, ply + 1, -beta, limits_.shortcuts ? -alpha : Infinite, reply);
            keys_.pop_back();

            if (score > best) {
                best = score;
                bestMove = move;
                if (!yesOrNo) {
                    line.assign(1, move);
                    line.insert(line.end(), reply.begin(), reply.end());
                }
            }
            alpha = std::max(alpha, score);
            if (limits_.shortcuts && alpha >= beta) {
                if (isQuiet(position, move))
                    rememberRefutation(position.sideToMove(), move, depth, ply);
                break;
            }
        }

        if (limits_.shortcuts) {
            const Bound bound = best <= alphaBefore ? Bound::AtMost : best >= beta ? Bound::AtLeast : Bound::Exact;
            table_.store({position.key(), toTable(best, ply), bestMove, static_cast<std::int8_t>(depth), bound});
        }
        return best;
    }

    /// If we're doing so well that we could even skip our turn, this position is
    /// good enough and the opponent will avoid it ("null move pruning"). With
    /// few pieces left that's wrong too often: there, having to move can be
    /// exactly what loses ("zugzwang"). So it takes two besides king and pawns.
    bool passingIsEnough(const Position& position, int depth, int ply, int beta) {
        const Color us = position.sideToMove();
        const Bitboard pieces = position.pieces(us) & ~position.pieces(us, Pawn) & ~position.pieces(us, King);
        if (depth < 3 || std::popcount(pieces) < 2 || mateIn(beta) != 0 || evaluate(position) < beta)
            return false;
        const Position next = position.afterPassing();
        std::vector<Move> reply;
        keys_.push_back(next.key());
        const int score = -negamax(next, std::max(depth - 3 - depth / 4, 0), ply + 1, -beta, -beta + 1, reply, false);
        keys_.pop_back();
        return score >= beta;
    }

    /// How many half-moves less to look ahead after the move in place `index`
    /// of the order ("late move reductions"). Captures, promotions, checks and
    /// moves that worked before always get the full depth.
    int lookLess(const Position& position, Move move, const Position& next, int depth, std::size_t index) const {
        if (depth < 3 || index < 4 || !isQuiet(position, move) || next.inCheck())
            return 0;
        return depth >= 6 && index >= 12 ? 2 : 1;
    }

    /// Judging a position in the middle of a trade is misleading: "I won a
    /// queen" looks great just before the queen is taken back. So keep going,
    /// with captures and promotions only, until things are quiet.
    ///
    /// Most of the time is spent here, so it doesn't check for stalemate. The
    /// next depth will.
    int followCaptures(const Position& position, int ply, int alpha, int beta) {
        countPosition();
        const bool inCheck = position.inCheck();
        if (position.halfmoveClock() >= 100)
            return inCheck && legalMoves(position).empty() ? -MateScore + ply : 0;
        if (insufficientMaterial(position))
            return 0;

        // Nobody has to capture, so the score is at least what it is now.
        // In check that isn't true: every way out must be tried.
        int best = -Infinite;
        if (!inCheck) {
            best = evaluate(position);
            alpha = std::max(alpha, best);
            if (limits_.shortcuts && alpha >= beta)
                return best;
        }

        const MoveList moves = inCheck ? legalMoves(position) : legalCaptures(position);
        if (inCheck && moves.empty())
            return -MateScore + ply;
        OrderedMoves ordered(moves, [&](Move move) { return capturePromise(position, move); });
        for (std::size_t i = 0; i < moves.size(); i++) {
            const Position next = position.after(ordered.next());
            const int score = -followCaptures(next, ply + 1, -beta, limits_.shortcuts ? -alpha : Infinite);
            best = std::max(best, score);
            alpha = std::max(alpha, score);
            if (limits_.shortcuts && alpha >= beta)
                break;
        }
        return best;
    }

    /// Hands out moves with the most promising first. The sooner a good one is
    /// tried, the more alpha-beta can skip.
    class OrderedMoves {
    public:
        template <typename Promise>
        OrderedMoves(const MoveList& moves, Promise promise) : size_(moves.size()) {
            std::size_t i = 0;
            for (Move move : moves) {
                moves_[i] = move;
                promise_[i++] = promise(move);
            }
        }

        Move next() {
            std::size_t best = given_;
            for (std::size_t i = given_ + 1; i < size_; i++)
                if (promise_[i] > promise_[best])
                    best = i;
            std::swap(moves_[best], moves_[given_]);
            std::swap(promise_[best], promise_[given_]);
            return moves_[given_++];
        }

    private:
        std::array<Move, 256> moves_;
        std::array<int, 256> promise_;
        std::size_t size_;
        std::size_t given_ = 0;
    };

    static PieceType capturedBy(const Position& position, Move move) {
        const Color us = position.sideToMove();
        if (move.to == position.enPassant() && position.pieceOn(us, move.from) == Pawn)
            return Pawn;
        return position.pieceOn(~us, move.to);
    }

    static bool isQuiet(const Position& position, Move move) {
        return move.promotion == NoPiece && capturedBy(position, move) == NoPiece;
    }

    static constexpr int CaptureFirst = 1'000'000;

    /// Taking something valuable with something cheap is the best bet.
    static int capturePromise(const Position& position, Move move) {
        const PieceType captured = capturedBy(position, move);
        int total = 0;
        if (captured != NoPiece)
            total += CaptureFirst + 10 * pieceValue(captured) - pieceValue(position.pieceOn(position.sideToMove(), move.from));
        if (move.promotion != NoPiece)
            total += CaptureFirst + pieceValue(move.promotion);
        return total;
    }

    /// First what was best here before, then captures, then quiet moves that
    /// worked in similar positions.
    int promise(const Position& position, Move move, int ply, const std::optional<Move>& remembered) const {
        if (remembered && move == *remembered)
            return 10 * CaptureFirst;
        if (const int capture = capturePromise(position, move); capture > 0)
            return capture;
        const auto& killers = killers_[static_cast<std::size_t>(ply)];
        if (move == killers[0]) return CaptureFirst - 1;
        if (move == killers[1]) return CaptureFirst - 2;
        return worked_[position.sideToMove()][static_cast<std::size_t>(move.from)][static_cast<std::size_t>(move.to)];
    }

    /// A quiet move was so good that the opponent won't allow this position.
    /// It may well be just as good after the opponent's other moves.
    void rememberRefutation(Color us, Move move, int depth, int ply) {
        auto& killers = killers_[static_cast<std::size_t>(ply)];
        if (move != killers[0]) {
            killers[1] = killers[0];
            killers[0] = move;
        }
        int& worked = worked_[us][static_cast<std::size_t>(move.from)][static_cast<std::size_t>(move.to)];
        worked = std::min(worked + depth * depth, CaptureFirst / 2);
    }

    /// "Mate in 3 from the start of the search" means something else when the
    /// same position comes up later, so the table counts from the position itself.
    static std::int16_t toTable(int score, int ply) {
        return static_cast<std::int16_t>(mateIn(score) == 0 ? score : score > 0 ? score + ply : score - ply);
    }
    static int fromTable(int score, int ply) {
        return mateIn(score) == 0 ? score : score > 0 ? score - ply : score + ply;
    }

    /// One repetition already counts as a draw: if a side could do better, it
    /// would have the first time.
    bool isRepetition(const Position& position) const {
        const std::size_t last = keys_.size() - 1;
        const std::size_t back = std::min(last, static_cast<std::size_t>(position.halfmoveClock()));
        for (std::size_t i = 4; i <= back; i += 2)
            if (keys_[last - i] == keys_[last])
                return true;
        return false;
    }

    void countPosition() {
        positions_++;
        // Depth 1 always finishes, so there is always a move to play.
        if (depth_ == 1 || positions_ % 1024 != 0)
            return;
        const bool hasLimit = limits_.time != std::chrono::milliseconds::max();
        if ((hasLimit && Clock::now() - start_ >= limits_.time) || (limits_.stop && *limits_.stop))
            throw OutOfTime{};
    }

    const Position root_;
    const SearchLimits limits_;
    TranspositionTable& table_;
    const Clock::time_point start_;
    std::vector<std::uint64_t> keys_;  // The game so far, then the moves being tried.
    std::array<std::array<Move, 2>, MaxDepth + 1> killers_{};
    std::array<std::array<std::array<int, 64>, 64>, 2> worked_{};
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
                    const std::function<void(const SearchResult&)>& onDepth, TranspositionTable* table) {
    if (table)
        return Searcher(history, limits, *table).run(onDepth);
    TranspositionTable own(limits.shortcuts ? 16 : 1);
    return Searcher(history, limits, own).run(onDepth);
}

}  // namespace chess
