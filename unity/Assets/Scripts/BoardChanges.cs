using System;
using System.Collections.Generic;

/// <summary>
/// Compares two boards, to know which pieces to slide, add and remove. It
/// doesn't care what happened in between, so castling, en passant, promotion
/// and taking back moves all work without special code.
/// </summary>
public static class BoardChanges
{
    /// <summary>The piece on From goes to To, and turns into Piece if it was something else (promotion).</summary>
    public readonly struct Slide
    {
        public readonly int From, To, Piece;
        public Slide(int from, int to, int piece) => (From, To, Piece) = (from, to, piece);
    }

    public sealed class Result
    {
        public readonly List<Slide> Slides = new List<Slide>();
        public readonly List<int> Removed = new List<int>();
        public readonly List<int> Added = new List<int>();
    }

    /// <summary>Boards are 64 numbers, as in <see cref="ChessEngine.PieceAt"/>.</summary>
    public static Result Between(int[] before, int[] after)
    {
        var gone = new List<int>();
        var arrived = new List<int>();
        for (int s = 0; s < 64; s++)
        {
            if (before[s] == after[s])
                continue;
            if (before[s] != 0) gone.Add(s);
            if (after[s] != 0) arrived.Add(s);
        }

        var result = new Result();
        // The same piece first. What's left of the same color is a pawn that
        // was promoted, or a promotion that was taken back.
        Match((from, to) => before[from] == after[to]);
        Match((from, to) => Math.Sign(before[from]) == Math.Sign(after[to]) &&
                            (Math.Abs(before[from]) == 1 || Math.Abs(after[to]) == 1) && Math.Abs(from % 8 - to % 8) <= 2);
        result.Removed.AddRange(gone);
        result.Added.AddRange(arrived);
        return result;

        void Match(Func<int, int, bool> fits)
        {
            for (int i = arrived.Count - 1; i >= 0; i--)
            {
                int to = arrived[i];
                int nearest = -1;
                foreach (int from in gone)
                    if (fits(from, to) && (nearest < 0 || Distance(from, to) < Distance(nearest, to)))
                        nearest = from;
                if (nearest < 0)
                    continue;
                result.Slides.Add(new Slide(nearest, to, after[to]));
                gone.Remove(nearest);
                arrived.RemoveAt(i);
            }
        }
    }

    /// <summary>The pieces one side has lost, biggest first. A promoted pawn isn't lost.</summary>
    public static List<int> Captured(int[] board, bool white)
    {
        int[] atStart = { 0, 8, 2, 2, 2, 1, 1 };
        var now = new int[7];
        foreach (int piece in board)
            if (piece != 0 && piece > 0 == white)
                now[Math.Abs(piece)]++;

        int promoted = 0;
        for (int type = 2; type <= 5; type++)
            promoted += Math.Max(0, now[type] - atStart[type]);

        var lost = new List<int>();
        for (int type = 5; type >= 1; type--)
        {
            int count = atStart[type] - now[type] - (type == 1 ? promoted : 0);
            for (int i = 0; i < count; i++)
                lost.Add(white ? type : -type);
        }
        return lost;
    }

    private static int Distance(int a, int b) => Math.Max(Math.Abs(a % 8 - b % 8), Math.Abs(a / 8 - b / 8));
}
