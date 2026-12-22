# Chess engine

A chess AI written from scratch in C++20, with no libraries. You will be able
to play against it in 3D in Unity.

> **Status:** part 1 of 5. The rules are complete and tested: every legal move
> in any position. It can't choose a good move yet; that's part 2.

## How it works

**The board is a handful of numbers.** A chessboard has 64 squares and a
`uint64_t` has 64 bits, so one number can hold all the white pawns, another all
the black rooks, and so on (a *bitboard*). "Which enemy pieces can this knight
take?" is then a single AND of two numbers.

**Finding legal moves takes two steps** ([`movegen.cpp`](src/movegen.cpp)):

1. List every move the pieces can make.
2. Play each one, and keep it only if our own king isn't in check afterwards.

The second step is simple, and it gets the hard cases right without special
code: pinned pieces, double check, and the rare en passant capture that
uncovers an attack on the king along the row. It's also the slow part, which
part 3 will deal with.

**Is a square attacked?** Look outwards from it: if a knight standing there
could reach an enemy knight, then that knight can reach the square. The same
works for every piece, with pawns looking the other way.

**A move makes a new position** instead of changing the old one, so there is
nothing to undo and no undo code to get wrong.

## How I know the rules are right

*Perft* counts every way the next few moves can go. The right answers are
[published](https://www.chessprogramming.org/Perft_Results), so one missing or
extra move among millions gives a wrong total. All of these match:

| Position | Depth | Final count |
|---|---|---|
| Start of the game | 6 | 119,060,324 |
| "Kiwipete": castling, pins, en passant | 5 | 193,690,690 |
| Rook endgame | 7 | 178,633,661 |
| Promotions | 6 | 706,045,033 |
| Position 5 | 5 | 89,941,194 |
| Position 6 | 5 | 164,075,551 |

Other tests check each special rule by itself and refuse impossible positions.
To test the tests, I broke four rules on purpose, one at a time: castling
through check, en passant, promotion, and castling after losing the rook. Both
groups of tests caught all four.

## Speed

About **32 million moves counted per second**, on one core of a Ryzen 7
7800X3D (1.49 billion in 46 s; the last move is counted without playing it).
Sliding pieces still walk square by square, and every move is tried to see if
it's legal. This is the "before" number for part 3.

## Build and run

Needs a C++20 compiler and CMake. Tested with GCC 16.2 on Windows.

```
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build
```

```
build/chess-cli moves                 # the board and every legal move
build/chess-cli perft 5               # count 5 moves deep, per first move
build/chess-cli moves "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"
build/chess-tests deep                # all the counts above, about 50 s
```

Positions are written in
[FEN](https://en.wikipedia.org/wiki/Forsyth%E2%80%93Edwards_Notation), the
usual one-line notation.

## Roadmap

- [x] Part 1: board and legal moves, checked against published counts
- [ ] Part 2: the AI: looking ahead and judging positions
- [ ] Part 3: making it fast, with before and after measurements
- [ ] Part 4: play against it in 3D, in Unity
- [ ] Part 5: matches against other engines to measure its strength
