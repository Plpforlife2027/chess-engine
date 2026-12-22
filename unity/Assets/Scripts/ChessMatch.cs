using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading.Tasks;
using UnityEngine;
using UnityEngine.InputSystem;

public enum Player { White, Black, WatchOnly }

/// <summary>How hard the computer tries.</summary>
public readonly struct Level
{
    public readonly string Name;
    public readonly int MaxDepth;
    public readonly int Milliseconds;

    private Level(string name, int maxDepth, int milliseconds) => (Name, MaxDepth, Milliseconds) = (name, maxDepth, milliseconds);

    public static readonly Level[] All =
    {
        new Level("Easy", 1, 1000),
        new Level("Medium", 4, 1000),
        new Level("Hard", 64, 3000),
    };
}

/// <summary>Runs a game: whose turn it is, the player's clicks and the computer's moves. The C++ engine knows the rules.</summary>
public sealed class ChessMatch : MonoBehaviour
{
    /// <summary>Even an instant reply waits this long, so you can see what happened.</summary>
    private const float ShortestThinkingTime = 0.6f;

    [SerializeField] private BoardView board;
    [SerializeField] private OrbitCamera view;

    private readonly int[] squares = new int[64];
    private readonly List<ChessMove> played = new List<ChessMove>();
    private readonly List<ChessMove> promotionChoices = new List<ChessMove>();
    private ChessEngine engine;
    private ChessMove[] legal = Array.Empty<ChessMove>();
    private Task<ChessThought?> thinking;
    private float thinkingSince;
    private int selected = -1;

    public bool Running { get; private set; }
    public Player Player { get; private set; }
    public Level Level { get; private set; } = Level.All[1];
    public GameState State { get; private set; }
    public bool WhiteToMove { get; private set; } = true;
    public bool InCheck { get; private set; }
    public ChessThought? LastThought { get; private set; }
    public IReadOnlyList<ChessMove> Played => played;

    /// <summary>Not empty while the player must choose what a pawn becomes.</summary>
    public IReadOnlyList<ChessMove> PromotionChoices => promotionChoices;

    public bool IsThinking => thinking != null;
    public bool PlayersTurn => Running && State == GameState.Playing && Player != Player.WatchOnly && WhiteToMove == (Player == Player.White);
    public bool CanUndo => Running && Player != Player.WatchOnly && played.Count >= MovesToUndo;

    /// <summary>Back to the player's own turn: their last move, and the reply if there was one.</summary>
    private int MovesToUndo => WhiteToMove == (Player == Player.White) ? 2 : 1;

#if UNITY_EDITOR
    public void SetParts(BoardView boardView, OrbitCamera orbitCamera) => (board, view) = (boardView, orbitCamera);
#endif

    private void Awake() => engine = new ChessEngine();

    private void Start() => Refresh(animate: false);

    private void OnDestroy() => engine?.Dispose();

    /// <param name="fen">Where to start, or null for the usual start.</param>
    public void StartGame(Player player, Level level, string fen = null)
    {
        thinking = null;
        if (!engine.Reset(fen))
            throw new ArgumentException($"'{fen}' isn't a chess position.");
        Player = player;
        Level = level;
        Running = true;
        LastThought = null;
        played.Clear();
        view.LookFrom(player != Player.Black);
        board.Face(player != Player.Black);
        Refresh(animate: false);
    }

    public void BackToMenu()
    {
        thinking = null;
        engine.StopThinking();
        Running = false;
        ClearSelection();
    }

    public void Undo()
    {
        if (!CanUndo)
            return;
        thinking = null; // Whatever it was thinking about is gone.
        for (int i = MovesToUndo; i > 0; i--)
        {
            engine.Undo();
            played.RemoveAt(played.Count - 1);
        }
        LastThought = null;
        Refresh(animate: true);
    }

    public void Promote(ChessMove choice)
    {
        if (promotionChoices.Contains(choice))
            Play(choice);
    }

    /// <summary>What a click on a square does: pick up a piece, or put it down.</summary>
    public void Click(int square)
    {
        if (!PlayersTurn || board.IsMoving)
            return;
        if (promotionChoices.Count > 0)
        {
            ClearSelection(); // Clicking elsewhere takes back the choice.
            return;
        }

        ChessMove[] moves = legal.Where(m => m.From == selected && m.To == square).ToArray();
        if (moves.Length == 1)
        {
            Play(moves[0]);
        }
        else if (moves.Length > 1)
        {
            promotionChoices.AddRange(moves);
        }
        else
        {
            bool own = square >= 0 && squares[square] != 0 && squares[square] > 0 == WhiteToMove;
            selected = own && square != selected ? square : -1;
            ShowHighlights();
        }
    }

    private void Update()
    {
        if (!Running || State != GameState.Playing)
            return;
        if (PlayersTurn)
        {
            Mouse mouse = Mouse.current;
            if (mouse != null && mouse.leftButton.wasPressedThisFrame && !ChessMenu.IsOver(mouse.position.ReadValue()))
                Click(board.SquareUnder(view.GetComponent<Camera>().ScreenPointToRay(mouse.position.ReadValue())));
            return;
        }

        if (thinking == null)
        {
            if (board.IsMoving)
                return;
            thinking = engine.ThinkAsync(Level.MaxDepth, Level.Milliseconds);
            thinkingSince = Time.time;
        }
        else if (thinking.IsCompleted && Time.time - thinkingSince >= ShortestThinkingTime)
        {
            ChessThought? thought = thinking.Result;
            thinking = null;
            if (!thought.HasValue)
            {
                Debug.LogError("The engine found no move in a game that isn't over.");
                Running = false;
                return;
            }
            LastThought = thought;
            Play(thought.Value.Move);
        }
    }

    private void Play(ChessMove move)
    {
        if (!engine.Play(move))
        {
            Debug.LogError($"The engine refused {move}.");
            return;
        }
        played.Add(move);
        Refresh(animate: true);
    }

    private void Refresh(bool animate)
    {
        for (int s = 0; s < 64; s++)
            squares[s] = engine.PieceAt(s);
        legal = engine.LegalMoves();
        State = engine.State;
        WhiteToMove = engine.WhiteToMove;
        InCheck = engine.InCheck;
        board.Show(squares, animate);
        ClearSelection();
    }

    private void ClearSelection()
    {
        selected = -1;
        promotionChoices.Clear();
        ShowHighlights();
    }

    private void ShowHighlights()
    {
        var colors = new Dictionary<int, Color>();
        if (played.Count > 0)
        {
            ChessMove last = played[played.Count - 1];
            colors[last.From] = colors[last.To] = new Color(0.95f, 0.8f, 0.2f, 0.4f);
        }
        if (InCheck)
            colors[Array.IndexOf(squares, WhiteToMove ? 6 : -6)] = new Color(0.9f, 0.1f, 0.1f, 0.65f);
        if (selected >= 0)
            colors[selected] = new Color(0.2f, 0.7f, 0.35f, 0.65f);
        board.Highlight(colors, legal.Where(m => m.From == selected).Select(m => m.To).ToHashSet());
    }
}
