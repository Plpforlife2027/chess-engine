using System.Linq;
using System.Threading;
using NUnit.Framework;
using UnityEngine;

public class ChessEngineTests
{
    private ChessEngine engine;

    [SetUp] public void SetUp() => engine = new ChessEngine();
    [TearDown] public void TearDown() => engine.Dispose();

    private static int Square(string name) => name[0] - 'a' + 8 * (name[1] - '1');

    private bool Play(string text)
    {
        ChessMove[] moves = engine.LegalMoves().Where(m => m.ToString() == text).ToArray();
        return moves.Length == 1 && engine.Play(moves[0]);
    }

    [Test]
    public void KnowsTheRules()
    {
        Assert.That(engine.LegalMoves(), Has.Length.EqualTo(20));
        Assert.That(engine.PieceAt(Square("e1")), Is.EqualTo(6));
        Assert.That(engine.PieceAt(Square("d8")), Is.EqualTo(-5));
        foreach (string move in new[] { "f2f3", "e7e5", "g2g4", "d8h4" })
            Assert.That(Play(move), Is.True, move);
        Assert.That(engine.State, Is.EqualTo(GameState.Checkmate));
        Assert.That(engine.WhiteToMove && engine.InCheck, Is.True);
    }

    [Test]
    public void PromotionsHaveNames()
    {
        Assert.That(engine.Reset("8/P6k/8/8/8/8/8/K7 w - - 0 1"), Is.True);
        Assert.That(engine.LegalMoves().Select(m => m.ToString()), Is.SupersetOf(new[] { "a7a8q", "a7a8r", "a7a8b", "a7a8n" }));
        Assert.That(engine.Reset("nonsense"), Is.False);
    }

    [Test]
    public void ThinksInTheBackground()
    {
        engine.Reset("kbK5/pp6/1P6/8/8/8/8/R7 w - - 0 1");
        ChessThought? thought = engine.ThinkAsync(6, 5000).Result;
        Assert.That(thought.HasValue, Is.True);
        Assert.That(thought.Value.Move.ToString(), Is.EqualTo("a1a6"));
        Assert.That(thought.Value.MateIn, Is.EqualTo(2));
        Assert.That(thought.Value.Positions, Is.GreaterThan(0));
    }

    [Test]
    public void StopsThinkingWhenTheGameChanges()
    {
        var watch = System.Diagnostics.Stopwatch.StartNew();
        var first = engine.ThinkAsync(64, 60000);
        Thread.Sleep(50);
        Assert.That(first.IsCompleted, Is.False);
        engine.Reset();
        Assert.That(first.Result.HasValue, Is.False);

        var second = engine.ThinkAsync(64, 60000); // Stopped before it may even have started.
        Assert.That(engine.Undo(), Is.False);
        Assert.That(second.Result.HasValue, Is.False);

        Assert.That(engine.ThinkAsync(2, 1000).Result.HasValue, Is.True);
        engine.ThinkAsync(64, 60000);
        engine.Dispose();
        Assert.That(watch.ElapsedMilliseconds, Is.LessThan(5000));
    }
}

public class BoardChangesTests
{
    /// <summary>The changes on the board when these moves are played, from the position before the last.</summary>
    private static BoardChanges.Result Changes(string fen, string move, bool backwards = false)
    {
        using var engine = new ChessEngine();
        Assert.That(engine.Reset(fen), Is.True);
        int[] before = Board(engine);
        Assert.That(engine.Play(engine.LegalMoves().Single(m => m.ToString() == move)), Is.True);
        return backwards ? BoardChanges.Between(Board(engine), before) : BoardChanges.Between(before, Board(engine));
    }

    private static int[] Board(ChessEngine engine) => Enumerable.Range(0, 64).Select(engine.PieceAt).ToArray();
    private static string Name(int s) => $"{(char)('a' + s % 8)}{s / 8 + 1}";

    private static string Describe(BoardChanges.Result r) => string.Join(" ",
        r.Slides.Select(s => $"{Name(s.From)}-{Name(s.To)}={s.Piece}").Concat(r.Removed.Select(s => "x" + Name(s))).Concat(r.Added.Select(s => "+" + Name(s))).OrderBy(s => s));

    [TestCase("4k3/8/8/8/8/8/4P3/4K3 w - - 0 1", "e2e4", "e2-e4=1")]
    [TestCase("4k3/8/8/3p4/4P3/8/8/4K3 w - - 0 1", "e4d5", "e4-d5=1 xd5")]
    [TestCase("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "e1g1", "e1-g1=6 h1-f1=4")]
    [TestCase("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "e1c1", "a1-d1=4 e1-c1=6")]
    [TestCase("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1", "e5d6", "e5-d6=1 xd5")]
    [TestCase("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", "a7a8q", "a7-a8=5")]
    [TestCase("1n2k3/P7/8/8/8/8/8/4K3 w - - 0 1", "a7b8n", "a7-b8=2 xb8")]
    [TestCase("4k3/8/8/3r4/8/8/8/3RK3 w - - 0 1", "d1d5", "d1-d5=4 xd5")]
    public void FindsWhatMoved(string fen, string move, string expected) => Assert.That(Describe(Changes(fen, move)), Is.EqualTo(expected));

    [TestCase("1n2k3/P7/8/8/8/8/8/4K3 w - - 0 1", "a7b8q", "+b8 b8-a7=1")]
    [TestCase("4k3/8/8/8/8/8/8/R3K2R w KQ - 0 1", "e1g1", "f1-h1=4 g1-e1=6")]
    public void TakesMovesBack(string fen, string move, string expected) => Assert.That(Describe(Changes(fen, move, true)), Is.EqualTo(expected));

    [Test]
    public void ReachesTheRightBoardFromAnyOther()
    {
        // Undo and new games skip over moves, so any two boards must work.
        using var engine = new ChessEngine();
        var random = new System.Random(5);
        int[] shown = new int[64];
        for (int i = 0; i < 2000; i++)
        {
            ChessMove[] moves = engine.LegalMoves();
            if (moves.Length == 0 || random.Next(60) == 0) engine.Reset();
            else engine.Play(moves[random.Next(moves.Length)]);
            if (random.Next(3) == 0)
                continue;

            int[] board = Board(engine);
            BoardChanges.Result changes = BoardChanges.Between(shown, board);
            foreach (int s in changes.Removed) shown[s] = 0;
            foreach (BoardChanges.Slide slide in changes.Slides) shown[slide.From] = 0;
            foreach (BoardChanges.Slide slide in changes.Slides) shown[slide.To] = slide.Piece;
            foreach (int s in changes.Added) shown[s] = board[s];
            Assert.That(shown, Is.EqualTo(board));
        }
    }

    [Test]
    public void CountsCapturedPieces()
    {
        using var engine = new ChessEngine();
        Assert.That(BoardChanges.Captured(Board(engine), true), Is.Empty);
        engine.Reset("rnb1kbnr/pppppppp/8/8/8/8/PPPPPPP1/RNBQKBN1 w - - 0 1");
        Assert.That(BoardChanges.Captured(Board(engine), true), Is.EqualTo(new[] { 4, 1 }));
        Assert.That(BoardChanges.Captured(Board(engine), false), Is.EqualTo(new[] { -5 }));
        engine.Reset("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPP1/RNBQKBNQ w - - 0 1"); // The h-pawn became a queen; a rook is gone.
        Assert.That(BoardChanges.Captured(Board(engine), true), Is.EqualTo(new[] { 4 }));
    }
}

public class ViewTests
{
    [Test]
    public void PiecesAreWellMade([Values(1, 2, 3, 4, 5, 6)] int type)
    {
        Mesh mesh = PieceMeshes.Create(type);
        Assert.That(mesh.triangles.Length, Is.GreaterThan(300));
        Assert.That(mesh.bounds.min.y, Is.EqualTo(0).Within(0.001f), "stands on the board");
        Assert.That(Mathf.Max(mesh.bounds.extents.x, mesh.bounds.extents.z), Is.LessThan(0.45f), "fits in its square");
        Vector3[] points = mesh.vertices, normals = mesh.normals;
        for (int i = 0; i < points.Length; i += 3) // No triangle shares points with another.
        {
            Vector3 a = points[i], b = points[i + 1], c = points[i + 2];
            Assert.That(Vector3.Dot(Vector3.Cross(b - a, c - a), normals[i]), Is.GreaterThan(0), "faces outwards");
        }
    }

    [Test]
    public void TallerPiecesAreWorthMore()
    {
        float Height(int type) => PieceMeshes.Create(type).bounds.max.y;
        Assert.That(Height(1), Is.LessThan(Height(4)));
        Assert.That(Height(3), Is.LessThan(Height(5)));
        Assert.That(Height(5), Is.LessThan(Height(6)));
    }

    [TestCase(GameState.Playing, true, false, Player.White, false, "Your turn.")]
    [TestCase(GameState.Playing, true, true, Player.White, false, "Check! Your turn.")]
    [TestCase(GameState.Playing, true, false, Player.Black, true, "The computer is thinking...")]
    [TestCase(GameState.Playing, false, false, Player.WatchOnly, true, "Black is thinking...")]
    [TestCase(GameState.Checkmate, true, true, Player.White, false, "Checkmate. The computer wins.")]
    [TestCase(GameState.Checkmate, true, true, Player.Black, false, "Checkmate. You win!")]
    [TestCase(GameState.Checkmate, true, true, Player.WatchOnly, false, "Checkmate. Black wins!")]
    public void SaysWhatIsHappening(GameState state, bool whiteToMove, bool check, Player player, bool thinking, string expected) =>
        Assert.That(MatchText.Status(state, whiteToMove, check, player, thinking), Is.EqualTo(expected));

    [TestCase(0, 0, "It thinks the game is even")]
    [TestCase(150, 0, "It thinks it's ahead by 1.5 pawns")]
    [TestCase(-320, 0, "It thinks it's behind by 3.2 pawns")]
    [TestCase(29995, 3, "It sees checkmate in 3")]
    [TestCase(-29996, -2, "It's getting checkmated in 2")]
    public void SaysWhatItThinks(int score, int mateIn, string expected) => Assert.That(MatchText.Opinion(score, mateIn), Is.EqualTo(expected));
}
