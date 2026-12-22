using System;
using System.Globalization;

/// <summary>What the panel says about the game.</summary>
public static class MatchText
{
    public static string Status(GameState state, bool whiteToMove, bool inCheck, Player player, bool thinking)
    {
        switch (state)
        {
            case GameState.Checkmate:
                if (player == Player.WatchOnly)
                    return $"Checkmate. {(whiteToMove ? "Black" : "White")} wins!";
                return whiteToMove == (player == Player.White) ? "Checkmate. The computer wins." : "Checkmate. You win!";
            case GameState.Stalemate: return "Draw: no legal moves (stalemate).";
            case GameState.Repetition: return "Draw: the same position three times.";
            case GameState.FiftyMoves: return "Draw: 50 moves without a capture or pawn move.";
            case GameState.TooFewPieces: return "Draw: too few pieces left to win.";
        }
        string check = inCheck ? "Check! " : "";
        if (player == Player.WatchOnly)
            return $"{check}{(whiteToMove ? "White" : "Black")} is thinking...";
        return check + (thinking || whiteToMove != (player == Player.White) ? "The computer is thinking..." : "Your turn.");
    }

    /// <summary>The computer's opinion, from the side that made the move.</summary>
    public static string Opinion(ChessThought thought) => Opinion(thought.Score, thought.MateIn);

    public static string Opinion(int score, int mateIn)
    {
        if (mateIn != 0)
            return mateIn > 0 ? $"It sees checkmate in {mateIn}" : $"It's getting checkmated in {-mateIn}";
        if (Math.Abs(score) < 30)
            return "It thinks the game is even";
        string pawns = (Math.Abs(score) / 100f).ToString("0.0", CultureInfo.InvariantCulture);
        return $"It thinks it's {(score > 0 ? "ahead" : "behind")} by {pawns} pawns";
    }

    public static string Count(long positions) =>
        positions < 1_000_000
            ? positions.ToString("N0", CultureInfo.InvariantCulture)
            : (positions / 1e6).ToString("0.0", CultureInfo.InvariantCulture) + " million";
}
