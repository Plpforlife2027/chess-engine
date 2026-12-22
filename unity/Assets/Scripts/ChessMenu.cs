using System.Collections.Generic;
using System.Text;
using UnityEngine;

/// <summary>The panel on the left: starting a game, what's happening, and what the computer is thinking.</summary>
[RequireComponent(typeof(ChessMatch))]
public sealed class ChessMenu : MonoBehaviour
{
    private const float Width = 330, Margin = 24, Padding = 22;
    private static readonly string[] PieceNames = { "", "Knight", "Bishop", "Rook", "Queen" };
    private static Rect panel;

    private ChessMatch match;
    private int level = 1;
    private GUIStyle title, text, small, button, chosen, background;
    private float styledFor;

    /// <summary>Everything is designed for a window 900 pixels high, and grows with it.</summary>
    private static float Scale => Screen.height / 900f;

    /// <summary>Whether the panel is under the mouse, so that a click there isn't also a move.</summary>
    public static bool IsOver(Vector2 mouse) => panel.Contains(new Vector2(mouse.x, Screen.height - mouse.y));

    private void Awake() => match = GetComponent<ChessMatch>();

    private void OnGUI()
    {
        if (!Mathf.Approximately(styledFor, Scale))
            CreateStyles();
        float s = Scale;
        panel = new Rect(Margin * s, Margin * s, Width * s, Screen.height - 2 * Margin * s);
        GUI.Box(panel, GUIContent.none, background);
        GUILayout.BeginArea(new Rect(panel.x + Padding * s, panel.y + Padding * s, panel.width - 2 * Padding * s, panel.height - 2 * Padding * s));
        GUILayout.Label("Chess", title);
        if (match.Running)
            GamePanel(s);
        else
            StartPanel(s);
        GUILayout.EndArea();
    }

    private void StartPanel(float s)
    {
        GUILayout.Label("Play against an AI written from scratch in C++.", text);
        GUILayout.Space(22 * s);
        GUILayout.Label("Level", small);
        GUILayout.BeginHorizontal();
        for (int i = 0; i < Level.All.Length; i++)
            if (GUILayout.Button(Level.All[i].Name, i == level ? chosen : button))
                level = i;
        GUILayout.EndHorizontal();
        GUILayout.Space(22 * s);
        if (GUILayout.Button("Play White", button)) match.StartGame(Player.White, Level.All[level]);
        if (GUILayout.Button("Play Black", button)) match.StartGame(Player.Black, Level.All[level]);
        if (GUILayout.Button("Watch it play itself", button)) match.StartGame(Player.WatchOnly, Level.All[level]);
        GUILayout.FlexibleSpace();
        if (GUILayout.Button("Quit", button)) Application.Quit();
    }

    private void GamePanel(float s)
    {
        GUILayout.Label(MatchText.Status(match.State, match.WhiteToMove, match.InCheck, match.Player, match.IsThinking), text);
        GUILayout.Space(14 * s);

        if (match.PromotionChoices.Count > 0)
        {
            GUILayout.Label("Your pawn becomes a:", small);
            foreach (ChessMove choice in new List<ChessMove>(match.PromotionChoices))
                if (GUILayout.Button(PieceNames[choice.Promotion], button))
                    match.Promote(choice);
        }
        else if (match.LastThought is ChessThought thought)
        {
            GUILayout.Label($"Its last move: {thought.Move}", small);
            GUILayout.Label(MatchText.Opinion(thought), small);
            GUILayout.Label($"Looked {thought.Depth} {(thought.Depth == 1 ? "turn" : "turns")} ahead", small);
            GUILayout.Label($"Compared {MatchText.Count(thought.Positions)} positions", small);
        }

        GUILayout.Space(14 * s);
        GUILayout.Label(RecentMoves(8), small);
        GUILayout.FlexibleSpace();
        GUILayout.Label("Right-drag to look around, scroll to zoom.", small);
        GUILayout.Space(8 * s);
        if (match.Player != Player.WatchOnly)
        {
            GUI.enabled = match.CanUndo;
            if (GUILayout.Button("Take back", button)) match.Undo();
            GUI.enabled = true;
        }
        if (GUILayout.Button("New game", button)) match.BackToMenu();
    }

    private string RecentMoves(int count)
    {
        var lines = new StringBuilder();
        int last = (match.Played.Count + 1) / 2;
        for (int number = Mathf.Max(1, last - count + 1); number <= last; number++)
        {
            int i = (number - 1) * 2;
            lines.Append(number).Append(".  ").Append(match.Played[i]);
            if (i + 1 < match.Played.Count)
                lines.Append("   ").Append(match.Played[i + 1]);
            lines.Append('\n');
        }
        return lines.ToString();
    }

    private void CreateStyles()
    {
        styledFor = Scale;
        int Size(float size) => Mathf.RoundToInt(size * Scale);
        var ink = new Color(0.95f, 0.92f, 0.86f);

        background = new GUIStyle { normal = { background = Plain(new Color(0.09f, 0.08f, 0.08f, 0.86f)) } };
        title = new GUIStyle(GUI.skin.label) { fontSize = Size(42), fontStyle = FontStyle.Bold, normal = { textColor = ink } };
        text = new GUIStyle(GUI.skin.label) { fontSize = Size(20), wordWrap = true, normal = { textColor = ink } };
        small = new GUIStyle(text) { fontSize = Size(16), normal = { textColor = new Color(0.78f, 0.74f, 0.68f) } };
        button = new GUIStyle(GUI.skin.button)
        {
            fontSize = Size(18),
            fixedHeight = Size(44),
            margin = new RectOffset(0, 0, Size(5), Size(5)),
            border = new RectOffset(0, 0, 0, 0),
            normal = { background = Plain(new Color(0.24f, 0.21f, 0.19f)), textColor = ink },
            hover = { background = Plain(new Color(0.34f, 0.29f, 0.25f)), textColor = Color.white },
            active = { background = Plain(new Color(0.55f, 0.40f, 0.22f)), textColor = Color.white },
        };
        chosen = new GUIStyle(button) { normal = { background = Plain(new Color(0.62f, 0.44f, 0.22f)), textColor = Color.white } };
        chosen.hover = chosen.normal;
    }

    private static Texture2D Plain(Color color)
    {
        var texture = new Texture2D(1, 1) { hideFlags = HideFlags.HideAndDontSave };
        texture.SetPixel(0, 0, color);
        texture.Apply();
        return texture;
    }
}
