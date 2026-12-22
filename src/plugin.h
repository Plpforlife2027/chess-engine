/* The engine as a C library, so that Unity (or anything else) can call it.
 *
 * A move is one number: from + 64 * to + 4096 * promotion, where squares count
 * from a1 = 0 to h8 = 63 and promotion is 0, or 1 knight, 2 bishop, 3 rook,
 * 4 queen.
 *
 * chess_think may run on its own thread. While it does, only chess_stop may be
 * called on the same game.
 */
#pragma once

#include <stdint.h>

#ifdef _WIN32
#define CHESS_API __declspec(dllexport)
#else
#define CHESS_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ChessGame ChessGame;

typedef struct ChessThought {
    int32_t move;
    int32_t score;     /* For the side that moves, in hundredths of a pawn. */
    int32_t mateIn;    /* Moves until checkmate, negative if it's losing, or 0. */
    int32_t depth;     /* Half-moves looked ahead. */
    int64_t positions; /* Positions looked at. */
} ChessThought;

/* A new game from the usual start, or NULL if there's no memory. */
CHESS_API ChessGame* chess_create(void);
CHESS_API void chess_destroy(ChessGame* game);

/* Starts again from a position in FEN, or from the usual start if fen is NULL.
 * Returns 0 and changes nothing if the FEN is wrong. */
CHESS_API int32_t chess_reset(ChessGame* game, const char* fen);

/* 0 is empty; 1 to 6 are White's pawn, knight, bishop, rook, queen and king;
 * -1 to -6 are Black's. */
CHESS_API int32_t chess_piece(const ChessGame* game, int32_t square);
CHESS_API int32_t chess_white_to_move(const ChessGame* game);
CHESS_API int32_t chess_in_check(const ChessGame* game);

/* 0 playing, 1 checkmate, 2 stalemate, 3 repetition, 4 fifty moves, 5 too few pieces. */
CHESS_API int32_t chess_state(const ChessGame* game);

/* Writes up to `capacity` legal moves and returns how many there are (at most 256). */
CHESS_API int32_t chess_legal_moves(const ChessGame* game, int32_t* moves, int32_t capacity);

/* Both return 1, or 0 if it can't be done. */
CHESS_API int32_t chess_play(ChessGame* game, int32_t move);
CHESS_API int32_t chess_undo(ChessGame* game);

/* Finds a move without playing it. Returns 0 if the game is over, or if
 * chess_stop interrupted it. */
CHESS_API int32_t chess_think(ChessGame* game, int32_t maxDepth, int32_t milliseconds, ChessThought* thought);

/* Makes the running chess_think return soon. Call chess_ready before the next
 * one: that way a stop that comes just before thinking starts isn't lost. */
CHESS_API void chess_stop(ChessGame* game);
CHESS_API void chess_ready(ChessGame* game);

#ifdef __cplusplus
}
#endif
