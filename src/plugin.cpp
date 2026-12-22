#include "plugin.h"

#include <algorithm>
#include <atomic>
#include <exception>

#include "game.hpp"
#include "search.hpp"

using namespace chess;

struct ChessGame {
    Game game;
    TranspositionTable table{64};
    std::atomic<bool> stop{false};
};

namespace {

std::int32_t pack(Move move) {
    return move.from + 64 * move.to + 4096 * (move.promotion == NoPiece ? 0 : move.promotion);
}

}  // namespace

// No C++ exception may leave these functions: C# couldn't catch it, and the
// whole game would crash.

ChessGame* chess_create() {
    try {
        return new ChessGame;
    } catch (const std::exception&) {
        return nullptr;
    }
}

void chess_destroy(ChessGame* game) { delete game; }

std::int32_t chess_reset(ChessGame* game, const char* fen) {
    try {
        game->game = Game(Position::fromFen(fen ? std::string_view(fen) : StartFen));
        return 1;
    } catch (const std::exception&) {
        return 0;
    }
}

std::int32_t chess_piece(const ChessGame* game, std::int32_t square) {
    if (square < 0 || square > 63)
        return 0;
    const Position& position = game->game.position();
    if (const PieceType white = position.pieceOn(White, square); white != NoPiece)
        return white + 1;
    if (const PieceType black = position.pieceOn(Black, square); black != NoPiece)
        return -(black + 1);
    return 0;
}

std::int32_t chess_white_to_move(const ChessGame* game) { return game->game.position().sideToMove() == White; }
std::int32_t chess_in_check(const ChessGame* game) { return game->game.position().inCheck(); }
std::int32_t chess_state(const ChessGame* game) { return static_cast<std::int32_t>(game->game.state()); }

std::int32_t chess_legal_moves(const ChessGame* game, std::int32_t* moves, std::int32_t capacity) {
    std::int32_t count = 0;
    for (Move move : legalMoves(game->game.position())) {
        if (count < capacity)
            moves[count] = pack(move);
        count++;
    }
    return count;
}

std::int32_t chess_play(ChessGame* game, std::int32_t packed) {
    if (game->game.state() != GameState::Playing)
        return 0;
    for (Move move : legalMoves(game->game.position())) {
        if (pack(move) != packed)
            continue;
        try {
            game->game.play(move);
            return 1;
        } catch (const std::exception&) {
            return 0;
        }
    }
    return 0;
}

std::int32_t chess_undo(ChessGame* game) { return game->game.undo(); }

std::int32_t chess_think(ChessGame* game, std::int32_t maxDepth, std::int32_t milliseconds, ChessThought* thought) {
    try {
        if (game->game.state() != GameState::Playing)
            return 0;
        SearchLimits limits;
        limits.depth = std::clamp(maxDepth, 1, MaxDepth);
        limits.time = std::chrono::milliseconds(std::max(milliseconds, 1));
        limits.stop = &game->stop;
        const SearchResult result = search(game->game.history(), limits, {}, &game->table);
        if (game->stop)
            return 0;
        *thought = {pack(result.best), result.score, mateIn(result.score), result.depth,
                    static_cast<std::int64_t>(result.positions)};
        return 1;
    } catch (const std::exception&) {
        return 0;
    }
}

void chess_stop(ChessGame* game) { game->stop = true; }
void chess_ready(ChessGame* game) { game->stop = false; }
