# Chess engine

A chess AI written from scratch in C++20, with no libraries. You will be able
to play against it in 3D in Unity.

> **Status:** part 2 of 5. You can play against it in the terminal. Next is
> making it faster, so it can look further ahead.

```
I play d8h4  (I see checkmate in 1; looked 2 deep, 0.0 million positions)

8  r . b . k b n r
7  p p p p . p p p
6  . . n . . . . .
5  . . . . p . . .
4  . . . . . . P q
3  P . . . . P . .
2  . P P P P . . P
1  R N B Q K B N R
   a b c d e f g h

Checkmate. I win!
```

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

## How I know the AI works

- **Skipping never changes the answer.** The tests search five positions twice,
  with and without pruning. The move, score and expected line are identical,
  with up to 169 times fewer positions.
- **Checkmate puzzles** in 1, 2 and 3 moves. A separate brute-force solver,
  which shares no search code with the AI, confirms each answer and that no
  faster mate exists.
- **Whole games.** It beats a player who makes random legal moves 10 times out
  of 10, and wins endgames with a queen, a rook, a pawn and two bishops.
- **Does the endgame code earn its place?** From 20 random positions with two
  bishops against a king, looking 3 deep, it wins 17 with the "drive the king to
  the edge" rule and 1 without it.
- **Testing the tests.** I broke the AI in six ways, one at a time. Five were
  caught. The sixth was that endgame rule, so I added the two-bishop endgames,
  which catch it.

How strong it is against other engines isn't measured yet; that's part 5.

## Speed

About **32 million moves counted per second**, on one core of a Ryzen 7
7800X3D (1.49 billion in 46 s; the last move is counted without playing it).
Sliding pieces still walk square by square, and every move is tried to see if
it's legal. This is the "before" number for part 3.

The AI looks at about **800,000 positions per second** and gets 6 half-moves
deep from the start of the game in 1.2 s.

## Build and run

Needs a C++20 compiler and CMake. Tested with GCC 16.2 on Windows.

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
build/chess-tests deep                # all the counts above, about 50 s
```

Positions are written in
[FEN](https://en.wikipedia.org/wiki/Forsyth%E2%80%93Edwards_Notation), the
usual one-line notation.

## Roadmap

- [x] Part 1: board and legal moves, checked against published counts
- [x] Part 2: the AI: looking ahead and judging positions
- [ ] Part 3: making it fast, with before and after measurements
- [ ] Part 4: play against it in 3D, in Unity
- [ ] Part 5: matches against other engines to measure its strength
