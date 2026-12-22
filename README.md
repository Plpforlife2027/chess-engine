# Chess engine

[![Tests](https://github.com/Plpforlife2027/chess-engine/actions/workflows/tests.yml/badge.svg)](https://github.com/Plpforlife2027/chess-engine/actions/workflows/tests.yml)

A chess AI written from scratch in C++20, with no libraries, and a 3D game in
Unity to play against it.

![The game in Unity: a chessboard in the middle of a game, and a panel showing what the AI is thinking](docs/game.png)

> **Status:** part 4 of 5. The AI and the game are playable. Next are matches
> against other engines, to measure how strong it is.

## How it thinks

**It assumes you'll play your best reply** ([`search.cpp`](src/search.cpp)). For
each of its moves it looks at all your answers, then all its answers to those,
and picks the move that leaves it best off even against perfect play
(*negamax*).

**It skips what can't matter.** If one reply already makes a move worse than
another it has found, there's no need to look at your other replies
(*alpha-beta pruning*). It tries promising moves first, such as taking a queen
with a pawn, so it can skip more.

**It finishes trades before judging.** "I won a queen" looks great one move
before the queen is taken back. So at the end of each line it keeps following
captures until things are quiet.

**It always has an answer ready.** It looks 1 deep, then 2, then 3, until time
runs out, and plays the best move from the last depth it finished.

**Judging a position** ([`evaluate.cpp`](src/evaluate.cpp)) adds up the pieces
and how good their squares are, using the well-known
[Simplified Evaluation](https://www.chessprogramming.org/Simplified_Evaluation_Function)
tables. The king hides early on and comes out as pieces leave the board.
Against a lone king, it also gets points for driving that king to the edge.

## How the rules work

**The board is a handful of numbers.** A chessboard has 64 squares and a
`uint64_t` has 64 bits, so one number can hold all the white pawns, another all
the black rooks, and so on (a *bitboard*). "Which enemy pieces can this knight
take?" is then a single AND of two numbers.

**Only legal moves are listed** ([`movegen.cpp`](src/movegen.cpp)). In check, a
move must take the attacker, block it, or move the king. A pinned piece may only
move along the line it's pinned on. En passant is the exception: it empties two
squares at once, which can uncover an attack on the king, so there it looks at
the board as it would be.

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
groups of tests caught all four. Another test plays 200 random games and checks
the captures and the key of all 28,738 positions.

## How I know the AI works

- **Shortcuts never change the answer.** The tests search five positions twice,
  with and without them. The move, score and expected line are identical, with
  up to 457 times fewer positions.
- **Being faster didn't either.** I compared it with part 2's engine on 1,042
  positions: 600 random ones at depth 4, 180 at depth 5, and 262 endgames at
  depth 7. Eight scores differed, all explained by one deliberate choice: at the
  very end of a line, while following captures, it no longer looks for stalemate
  or repetition. Leaving out the stalemate check alone makes it nearly twice as
  fast, and the next depth sees both anyway. With the checks put back, every
  score matches.
- **Checkmate puzzles** in 1, 2 and 3 moves. A separate brute-force solver,
  which shares no search code with the AI, confirms each answer and that no
  faster mate exists.
- **Whole games.** It beats a player who makes random legal moves 10 times out
  of 10, and wins endgames with a queen, a rook, a pawn and two bishops.
- **Does the endgame code earn its place?** From 20 random positions with two
  bishops against a king, looking 3 deep, it wins 17 with the "drive the king to
  the edge" rule and 1 without it.
- **Testing the tests.** I broke the AI in six ways and the faster code in nine,
  one at a time. Four got past the tests at first, so I added tests that catch
  them. One made it announce mate in 2 when it takes 3.

How strong it is against other engines isn't measured yet; that's part 5.

## Speed

Part 3 made it **28 times faster**: the same six positions, 6 half-moves deep,
with the same best moves and scores.

| | Positions looked at | Time |
|---|---|---|
| Part 2 | 6,665,810 | 7.80 s |
| + faster move finding | 6,665,810 | 1.97 s |
| + remembering, better order, quicker questions | 1,734,459 | 0.28 s |

From the start of the game, 5 seconds now get it **10 half-moves deep instead
of 6**. Counting moves (perft) went from 32 to about 190 million per second.
All on one core of a Ryzen 7 7800X3D.

**Finding moves** ([`movegen.cpp`](src/movegen.cpp),
[`attacks.cpp`](src/attacks.cpp)). It used to play every move to see if it was
legal, and walk square by square along rows and diagonals. Now it first works
out what's giving check and which pieces are pinned, and looks up where a rook
or bishop can go in a table (*magic bitboards*). It lists moves in the same
order as before, which is why the number of positions didn't change at all.

**Remembering positions** ([`table.hpp`](src/table.hpp)). Different move orders
often reach the same position. Each position gets a 64-bit key, and the table
remembers its score and best move (a *transposition table*).

**Trying better moves first.** A quiet move that was too good for the opponent
to allow is tried early in similar positions (*killer moves* and *history*).

**Asking quicker questions.** The first move is usually the best, so for the
others it only asks "is this better?", and finds out by how much only if the
answer is yes (*principal variation search*).

At 8 deep, the table saves 72% of the positions and the better order 45%.

## The game

The rules and the AI are all C++. Unity only shows the board and passes on clicks.

- **C++ as a plugin.** [`plugin.h`](src/plugin.h) offers the engine as 13 plain C
  functions in one DLL, and [`ChessEngine.cs`](unity/Assets/Scripts/ChessEngine.cs)
  calls them from C#. No C++ exception may cross that border, because it would
  crash the game. The plugin's tests are written in C, to prove that nothing
  else is needed.
- **The game never freezes.** The AI thinks on another thread. A new game, taking
  a move back or quitting stops it first, almost at once, and its memory is
  never touched while it thinks.
- **The board only compares.** After every change, the game compares the board it
  shows with the engine's ([`BoardChanges.cs`](unity/Assets/Scripts/BoardChanges.cs))
  and slides whatever moved. So castling, en passant, promotion and taking moves
  back need no code of their own there.
- **Pieces made in code.** They're outlines spun around like on a lathe
  ([`PieceMeshes.cs`](unity/Assets/Scripts/PieceMeshes.cs)), and so is the knock when
  one lands. There are no downloaded models or sounds.
- **Tests.** 35 run in Unity. The built game can also play by itself: it clicked
  through castling and normal moves for both sides with a pretend mouse, ignored
  an illegal move, and played two whole games to checkmate.

To play, build the C++ first (below), which also copies the plugin into the Unity
project. Then open `unity` in Unity 6000.3 and press Play in `Assets/Scenes/Main`,
or make a Windows build with **Chess > Build Windows Game**.

## Build and run

Needs a C++20 compiler and CMake. Every push is built and tested with GCC
and Clang on Linux and Visual C++ on Windows.

```
cmake -B build -G Ninja
cmake --build build
ctest --test-dir build
```

```
build/chess-cli play                  # you are White, it thinks 3 s per move
build/chess-cli play black 10         # you are Black, it thinks 10 s
build/chess-cli best 5                # the best move it finds in 5 s
build/chess-cli moves                 # the board and every legal move
build/chess-cli perft 5               # count 5 moves deep, per first move
build/chess-cli moves "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"
build/chess-tests deep                # all the counts above, about 8 s
```

Positions are written in
[FEN](https://en.wikipedia.org/wiki/Forsyth%E2%80%93Edwards_Notation), the
usual one-line notation.

## Roadmap

- [x] Part 1: board and legal moves, checked against published counts
- [x] Part 2: the AI: looking ahead and judging positions
- [x] Part 3: making it fast, with before and after measurements
- [x] Part 4: play against it in 3D, in Unity
- [ ] Part 5: matches against other engines to measure its strength
