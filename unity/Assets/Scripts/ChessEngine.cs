using System;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

public enum GameState { Playing, Checkmate, Stalemate, Repetition, FiftyMoves, TooFewPieces }

/// <summary>A move as the C++ engine packs it into one number (see plugin.h).</summary>
public readonly struct ChessMove
{
    public readonly int Packed;
    public ChessMove(int packed) => Packed = packed;

    public int From => Packed & 63;
    public int To => (Packed >> 6) & 63;

    /// <summary>0, or what the pawn becomes: 1 knight, 2 bishop, 3 rook, 4 queen.</summary>
    public int Promotion => Packed >> 12;

    public override string ToString() => Square(From) + Square(To) + (Promotion == 0 ? "" : " nbrq"[Promotion].ToString());

    private static string Square(int s) => $"{(char)('a' + s % 8)}{s / 8 + 1}";
}

[StructLayout(LayoutKind.Sequential)]
public struct ChessThought
{
    private readonly int move;
    public readonly int Score;
    public readonly int MateIn;
    public readonly int Depth;
    public readonly long Positions;

    public ChessMove Move => new ChessMove(move);
}

/// <summary>
/// The C++ engine: all the rules, and the AI. Use it from the main thread;
/// only <see cref="ThinkAsync"/> works in the background, and everything that
/// would disturb it stops it first.
/// </summary>
public sealed class ChessEngine : IDisposable
{
    private readonly int[] moveBuffer = new int[256];
    private IntPtr game;
    private Task thinking = Task.CompletedTask;

    public ChessEngine()
    {
        game = Native.chess_create();
        if (game == IntPtr.Zero)
            throw new OutOfMemoryException("The chess engine couldn't start.");
    }

    public bool WhiteToMove => Native.chess_white_to_move(Handle) != 0;
    public bool InCheck => Native.chess_in_check(Handle) != 0;
    public GameState State => (GameState)Native.chess_state(Handle);

    /// <summary>0 is empty, 1 to 6 White's pawn to king, -1 to -6 Black's.</summary>
    public int PieceAt(int square) => Native.chess_piece(Handle, square);

    public ChessMove[] LegalMoves()
    {
        int count = Math.Min(Native.chess_legal_moves(Handle, moveBuffer, moveBuffer.Length), moveBuffer.Length);
        var moves = new ChessMove[count];
        for (int i = 0; i < count; i++)
            moves[i] = new ChessMove(moveBuffer[i]);
        return moves;
    }

    /// <summary>Starts again, from a position in FEN or the usual start. False if the FEN is wrong.</summary>
    public bool Reset(string fen = null)
    {
        StopThinking();
        return Native.chess_reset(Handle, fen) != 0;
    }

    public bool Play(ChessMove move)
    {
        StopThinking();
        return Native.chess_play(Handle, move.Packed) != 0;
    }

    public bool Undo()
    {
        StopThinking();
        return Native.chess_undo(Handle) != 0;
    }

    /// <summary>Finds a move without freezing the game. Null if it was stopped, or the game is over.</summary>
    public Task<ChessThought?> ThinkAsync(int maxDepth, int milliseconds)
    {
        StopThinking();
        IntPtr handle = Handle;
        Native.chess_ready(handle);
        var task = Task.Run(() =>
            Native.chess_think(handle, maxDepth, milliseconds, out ChessThought thought) != 0 ? thought : (ChessThought?)null);
        thinking = task;
        return task;
    }

    /// <summary>Returns once the engine is really idle. It checks for this every 1,024 positions, so that is almost at once.</summary>
    public void StopThinking()
    {
        if (thinking.IsCompleted)
            return;
        Native.chess_stop(Handle);
        thinking.Wait();
    }

    public void Dispose()
    {
        if (game == IntPtr.Zero)
            return;
        StopThinking(); // Freeing its memory while it thinks would crash the game.
        Native.chess_destroy(game);
        game = IntPtr.Zero;
    }

    private IntPtr Handle => game != IntPtr.Zero ? game : throw new ObjectDisposedException(nameof(ChessEngine));

    private static class Native
    {
        private const string Library = "chess_plugin";

        [DllImport(Library)] public static extern IntPtr chess_create();
        [DllImport(Library)] public static extern void chess_destroy(IntPtr game);
        [DllImport(Library)] public static extern int chess_reset(IntPtr game, [MarshalAs(UnmanagedType.LPStr)] string fen);
        [DllImport(Library)] public static extern int chess_piece(IntPtr game, int square);
        [DllImport(Library)] public static extern int chess_white_to_move(IntPtr game);
        [DllImport(Library)] public static extern int chess_in_check(IntPtr game);
        [DllImport(Library)] public static extern int chess_state(IntPtr game);
        [DllImport(Library)] public static extern int chess_legal_moves(IntPtr game, [Out] int[] moves, int capacity);
        [DllImport(Library)] public static extern int chess_play(IntPtr game, int move);
        [DllImport(Library)] public static extern int chess_undo(IntPtr game);
        [DllImport(Library)] public static extern int chess_think(IntPtr game, int maxDepth, int milliseconds, out ChessThought thought);
        [DllImport(Library)] public static extern void chess_stop(IntPtr game);
        [DllImport(Library)] public static extern void chess_ready(IntPtr game);
    }
}
