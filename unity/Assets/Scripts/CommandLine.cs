using System;
using System.Collections;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.InputSystem.LowLevel;

/// <summary>
/// Options to play and take a picture without anyone at the PC, for checking a
/// build. Moves are clicked with a pretend mouse, so they go the same way as
/// real ones: --play white|black|watch, --level 0-2, --fen "...",
/// --moves e2e4,e7e5, --speed 10, --screenshot file.png and --after seconds
/// (or --after end, when the game is over).
/// </summary>
public sealed class CommandLine : MonoBehaviour
{
    private Mouse mouse;

    private IEnumerator Start()
    {
        yield return null;
        if (float.TryParse(Option("--speed"), out float speed))
            Time.timeScale = Mathf.Clamp(speed, 1, 50);
        var match = GetComponent<ChessMatch>();
        if (Option("--play") is string side)
        {
            Player player = side == "black" ? Player.Black : side == "watch" ? Player.WatchOnly : Player.White;
            int level = int.TryParse(Option("--level"), out int l) ? Mathf.Clamp(l, 0, Level.All.Length - 1) : 1;
            match.StartGame(player, Level.All[level], Option("--fen"));
            foreach (string move in (Option("--moves") ?? "").Split(new[] { ',' }, StringSplitOptions.RemoveEmptyEntries))
            {
                yield return new WaitUntil(() => match.PlayersTurn && !FindAnyObjectByType<BoardView>().IsMoving);
                yield return ClickOn(SquareOf(move, 0));
                if (move.Length >= 4)
                    yield return ClickOn(SquareOf(move, 2));
            }
        }
        if (Option("--screenshot") is string path)
        {
            if (Option("--after") == "end")
                yield return new WaitUntil(() => match.State != GameState.Playing);
            yield return new WaitForSeconds(float.TryParse(Option("--after"), out float seconds) ? seconds : 2);
            ScreenCapture.CaptureScreenshot(path);
            yield return new WaitForSecondsRealtime(1);
            Debug.Log($"[Chess] {match.Played.Count} moves played ({string.Join(" ", match.Played)}), {match.State}, screenshot {path}");
            Application.Quit();
        }
    }

    private IEnumerator ClickOn(int square)
    {
        if (mouse == null)
        {
            InputSystem.settings.backgroundBehavior = InputSettings.BackgroundBehavior.IgnoreFocus;
            mouse = InputSystem.AddDevice<Mouse>("Pretend mouse");
        }
        yield return new WaitForSeconds(1.2f); // Until the camera has settled.
        var state = new MouseState { position = Camera.main.WorldToScreenPoint(BoardView.PositionOf(square) + Vector3.up * 0.05f) };
        InputSystem.QueueStateEvent(mouse, state);
        yield return null;
        InputSystem.QueueStateEvent(mouse, state.WithButton(MouseButton.Left));
        yield return null;
        InputSystem.QueueStateEvent(mouse, state);
        yield return null;
    }

    private static int SquareOf(string text, int start) => text[start] - 'a' + 8 * (text[start + 1] - '1');

    private static string Option(string name)
    {
        string[] args = Environment.GetCommandLineArgs();
        int i = Array.IndexOf(args, name);
        return i >= 0 && i + 1 < args.Length ? args[i + 1] : null;
    }
}
