# Chess engine

[![Tests](https://github.com/Plpforlife2027/chess-engine/actions/workflows/tests.yml/badge.svg)](https://github.com/Plpforlife2027/chess-engine/actions/workflows/tests.yml)

A chess AI written from scratch in C++20, with no libraries, and a 3D game in
Unity to play against it.

**[Download the game for Windows](https://github.com/Plpforlife2027/chess-engine/releases/latest)**, unzip it and open `Chess.exe`.

![The game in Unity: the AI gives up its bishop and then its queen, and checkmates with a rook](docs/gameplay.webp)

*The AI plays White, on Medium, in a position from Paul Morphy's famous "Opera
Game" of 1858. It finds his queen sacrifice and the checkmate by itself. A script
clicks Black's moves, the same ones as in 1858.*

**Strength: about 2040** on the scale of the CCRL Blitz computer rating list,
measured in 300 games against five rated engines ([how](#how-strong-is-it)).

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

**It guesses what isn't worth a deep look.** If it could skip its turn and still
be doing well, the position is good enough (*null move pruning*). Moves far down
the list get a shallower look first, and a full one only if they surprise (*late
move reductions*). Unlike the shortcuts above, these can be wrong, so they had to
[earn their place](#how-strong-is-it).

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

- **Shortcuts never change the answer.** With guessing off, the tests search five
  positions twice, with and without the shortcuts. The move, score and expected line are identical, with
  up to 457 times fewer positions.
- **Being faster didn't either.** I compared it with part 2's engine on 1,042
  positions: 600 random ones at depth 4, 180 at depth 5, and 262 endgames at
  depth 7. Eight scores differed, all explained by one deliberate choice: at the
  very end of a line, while following captures, it no longer looks for stalemate
  or repetition. Leaving out the stalemate check alone makes it nearly twice as
  fast, and the next depth sees both anyway. With the checks put back, every
  score matches.
- **Guesses don't miss the obvious.** A chess puzzle by Paul Morphy showed that
  trusting "I could even skip my turn" is wrong with a single piece left, because
  there, having to move can be what loses. It never found the mate, however deep
  it looked. Now it only guesses that with two pieces or more.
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

## How strong is it?

It speaks [UCI](https://www.chessprogramming.org/UCI) ([`uci.cpp`](src/uci.cpp)),
the protocol chess programs use to play each other. So I had it play 60 games
against each of five engines with a published CCRL Blitz rating: 30 balanced random
openings, each played with both colors, 8 seconds per side plus 0.08 per move.

| Opponent | Rating | Won | Drew | Lost | Score |
|---|---|---|---|---|---|
| MinimalChess 0.4.1 | 1816 | 33 | 12 | 15 | 65% |
| Blunder 5.0.0 | 2080 | 28 | 12 | 20 | 57% |
| MinimalChess 0.5 | 2217 | 17 | 4 | 39 | 32% |
| Blunder 7.2.0 | 2425 | 4 | 5 | 51 | 11% |
| MinimalChess 0.6 | 2443 | 1 | 5 | 54 | 6% |

[`rate.mjs`](matches/rate.mjs) finds the rating that best explains those results:

| Version | Rating | 95% range | Typical depth |
|---|---|---|---|
| Exact search only | 1902 | 1790 to 1988 | 7 |
| **+ the two guesses** | **2044** | **1978 to 2099** | **10** |

The new version also beat the old one directly: 61 wins, 29 draws and 30 losses
in 120 faster games.

What this does and doesn't say:

- It's a rating among chess programs. Ratings of human players, such as FIDE or
  chess.com, use other scales.
- The list's own games are longer (2 minutes plus 1 second per move), and an
  engine can do relatively better or worse at other speeds.
- MinimalChess writes promotions in a way the match program rejects (`a7a8Q`), which
  would have been free wins. A small translator fixed that before these games.

The matches were run with [fastchess](https://github.com/Disservin/fastchess), and the
opponents are [MinimalChess](https://github.com/lithander/MinimalChessEngine) and
[Blunder](https://github.com/deanmchris/blunder).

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

Part 5's guesses then took 10 deep from the start of the game from 3.6 s to 0.11 s,
though those 10 are no longer a full look at everything.

Without them, at 8 deep, the table saves 72% of the positions and the better order 45%.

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

To play, [download it](https://github.com/Plpforlife2027/chess-engine/releases/latest). To build it yourself, build the C++ first (below), which also copies the plugin into the Unity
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
build/chess-cli                       # speaks UCI, for chess programs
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
- [x] Part 5: matches against other engines to measure its strength
