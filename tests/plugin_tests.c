/* Uses the plugin the way Unity does. Written in C, to prove it needs no C++. */
#include <stdio.h>
#include <string.h>

#include "../src/plugin.h"

static int failures = 0;

static void check(int ok, const char* what) {
    if (ok)
        return;
    failures++;
    printf("FAILED: %s\n", what);
}

static int32_t move(const char* text, int32_t promotion) {
    const int32_t from = (text[0] - 'a') + 8 * (text[1] - '1'), to = (text[2] - 'a') + 8 * (text[3] - '1');
    return from + 64 * to + 4096 * promotion;
}

int main(void) {
    int32_t moves[256];
    ChessThought thought;
    ChessGame* game = chess_create();
    if (!game)
        return 1;

    check(chess_piece(game, 4) == 6 && chess_piece(game, 60) == -6, "kings on e1 and e8");
    check(chess_piece(game, 8) == 1 && chess_piece(game, 57) == -2 && chess_piece(game, 30) == 0, "pawn, knight, empty");
    check(chess_piece(game, -1) == 0 && chess_piece(game, 64) == 0, "squares off the board are empty");
    check(chess_legal_moves(game, moves, 256) == 20, "20 moves at the start");
    moves[3] = -5;
    check(chess_legal_moves(game, moves, 3) == 20 && moves[3] == -5, "must not write past the capacity");

    check(!chess_undo(game), "nothing to undo yet");
    check(!chess_play(game, move("e2e5", 0)) && !chess_play(game, -1), "illegal moves are refused");
    check(chess_play(game, move("e2e4", 0)) && !chess_white_to_move(game), "e2e4, then it's Black's turn");
    check(chess_undo(game) && chess_white_to_move(game) && chess_piece(game, 12) == 1, "undo puts it back");

    check(!chess_reset(game, "nonsense") && chess_legal_moves(game, moves, 256) == 20, "a bad FEN changes nothing");
    check(chess_reset(game, "8/P6k/8/8/8/8/8/K7 w - - 0 1"), "a good FEN");
    check(!chess_play(game, move("a7a8", 0)) && chess_play(game, move("a7a8", 1)), "promoting needs a piece");
    check(chess_piece(game, 56) == 2, "it became a knight");

    /* Morphy's mate in 2, played by the engine for both sides. */
    chess_reset(game, "kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1");
    check(chess_think(game, 6, 5000, &thought) && thought.move == move("a1a6", 0) && thought.mateIn == 2, "finds the mate");
    check(thought.depth > 0 && thought.positions > 0, "says how much it looked at");
    while (chess_state(game) == 0 && chess_think(game, 6, 5000, &thought))
        check(chess_play(game, thought.move), "its own move is legal");
    check(chess_state(game) == 1 && chess_in_check(game) && !chess_white_to_move(game), "ends in checkmate");
    check(!chess_think(game, 6, 1000, &thought) && !chess_play(game, 0), "no thinking or moving after the end");

    /* A stop that comes before the thinking starts must still work. */
    chess_reset(game, NULL);
    chess_stop(game);
    check(!chess_think(game, 64, 60000, &thought), "stopped");
    chess_ready(game);
    check(chess_think(game, 3, 60000, &thought), "ready again");

    chess_destroy(game);
    printf(failures ? "%d failed.\n" : "All good.\n", failures);
    return failures != 0;
}
