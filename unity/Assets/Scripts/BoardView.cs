using System.Collections.Generic;
using UnityEngine;

/// <summary>Shows the board and its pieces, and knows which square is under the mouse. It knows no rules.</summary>
public sealed class BoardView : MonoBehaviour
{
    private const float SlideSeconds = 0.32f;

    [SerializeField] private Material whitePiece, blackPiece, lightSquare, darkSquare, frame, table, highlight;

    private readonly Piece[] pieces = new Piece[64];
    private readonly List<GameObject> captured = new List<GameObject>();
    private readonly Mesh[] meshes = new Mesh[7];
    private readonly Renderer[] tints = new Renderer[64];
    private readonly GameObject[] dots = new GameObject[64];
    private readonly List<TextMesh> labels = new List<TextMesh>();
    private readonly int[] shown = new int[64];
    private MaterialPropertyBlock block;
    private PieceSet set;
    private AudioSource sound;
    private bool whiteIsNear = true;

    /// <summary>A piece on the board, possibly on its way to a square.</summary>
    private sealed class Piece
    {
        public Transform Body;
        public Vector3 From;
        public Vector3 To;
        public float Started = float.NegativeInfinity;
        public bool Jumps;
    }

    public bool IsMoving { get; private set; }

#if UNITY_EDITOR
    public void SetMaterials(Material white, Material black, Material light, Material dark, Material edge, Material ground, Material glow) =>
        (whitePiece, blackPiece, lightSquare, darkSquare, frame, table, highlight) = (white, black, light, dark, edge, ground, glow);
#endif

    private void Awake()
    {
        block = new MaterialPropertyBlock();
        set = Resources.Load<PieceSet>("PieceSet");
        for (int type = 1; type <= 6; type++)
            meshes[type] = PieceMeshes.Create(type);
        BuildBoard();
        BuildSound();
    }

    private void Update()
    {
        IsMoving = false;
        foreach (Piece piece in pieces)
        {
            if (piece == null || piece.Body.localPosition == piece.To)
                continue;
            float t = (Time.time - piece.Started) / SlideSeconds;
            if (t >= 1)
            {
                piece.Body.localPosition = piece.To;
                continue;
            }
            IsMoving = true;
            piece.Body.localPosition = Vector3.Lerp(piece.From, piece.To, Mathf.SmoothStep(0, 1, t)) +
                                       Vector3.up * (Mathf.Sin(t * Mathf.PI) * (piece.Jumps ? 1.3f : 0.15f));
        }
    }

    public static Vector3 PositionOf(int square) => new Vector3(square % 8 - 3.5f, 0, square / 8 - 3.5f);

    /// <summary>Makes the pieces match the board, sliding the ones that moved.</summary>
    public void Show(int[] board, bool animate)
    {
        BoardChanges.Result changes = BoardChanges.Between(shown, board);
        foreach (int square in changes.Removed)
            Remove(square);

        // Lift all the sliding pieces off first: one may go where another still stands.
        var lifted = new List<(BoardChanges.Slide slide, Piece piece)>();
        foreach (BoardChanges.Slide slide in changes.Slides)
        {
            lifted.Add((slide, pieces[slide.From]));
            pieces[slide.From] = null;
        }
        foreach (var (slide, old) in lifted)
        {
            Piece piece = old;
            if (shown[slide.From] != slide.Piece)
            {
                piece = Create(slide.Piece, old.Body.localPosition);
                Destroy(old.Body.gameObject);
            }
            pieces[slide.To] = piece;
            piece.From = piece.Body.localPosition;
            piece.To = PositionOf(slide.To);
            piece.Started = animate ? Time.time : float.NegativeInfinity;
            piece.Jumps = Mathf.Abs(slide.Piece) == 2;
            piece.Body.name = NameOf(slide.To);
            IsMoving |= animate;
        }
        foreach (int square in changes.Added)
        {
            pieces[square] = Create(board[square], PositionOf(square));
            pieces[square].Body.name = NameOf(square);
        }

        board.CopyTo(shown, 0);
        ShowCaptured(board);
        if (animate && lifted.Count > 0)
            sound.PlayDelayed(SlideSeconds * 0.8f);
    }

    /// <summary>Colors squares, and puts dots on the ones a piece may go to.</summary>
    public void Highlight(IReadOnlyDictionary<int, Color> colors, ICollection<int> targets)
    {
        for (int s = 0; s < 64; s++)
        {
            bool colored = colors.TryGetValue(s, out Color color);
            bool target = targets.Contains(s);
            if (target && shown[s] != 0)
            {
                colored = true; // A dot would be hidden under the piece.
                color = new Color(0.95f, 0.45f, 0.2f, 0.6f);
            }
            tints[s].enabled = colored;
            if (colored)
                SetColor(tints[s], color);
            dots[s].SetActive(target && shown[s] == 0);
        }
    }

    /// <summary>Turns the letters, numbers and captured pieces towards one player.</summary>
    public void Face(bool white)
    {
        whiteIsNear = white;
        ShowCaptured(shown);
        for (int i = 0; i < 8; i++)
        {
            float near = white ? -4.27f : 4.27f;
            Quaternion turn = Quaternion.Euler(90, white ? 0 : 180, 0);
            labels[i].transform.SetPositionAndRotation(new Vector3(i - 3.5f, 0.03f, near), turn);
            labels[8 + i].transform.SetPositionAndRotation(new Vector3(near, 0.03f, i - 3.5f), turn);
        }
    }

    /// <summary>The square under a ray from the camera, or -1. A piece counts as its square, even where it hides others.</summary>
    public int SquareUnder(Ray ray)
    {
        if (Physics.Raycast(ray, out RaycastHit hit, 100))
            for (int s = 0; s < 64; s++)
                if (pieces[s] != null && hit.transform == pieces[s].Body)
                    return s;

        if (!new Plane(Vector3.up, Vector3.zero).Raycast(ray, out float distance))
            return -1;
        Vector3 point = ray.GetPoint(distance);
        int file = Mathf.FloorToInt(point.x + 4), rank = Mathf.FloorToInt(point.z + 4);
        return file < 0 || file > 7 || rank < 0 || rank > 7 ? -1 : rank * 8 + file;
    }

    private Piece Create(int piece, Vector3 position)
    {
        GameObject body = CreateModel(piece);
        body.transform.SetParent(transform, false);
        body.transform.localPosition = position;

        // A simple shape to click on, whatever the model looks like.
        var capsule = body.AddComponent<CapsuleCollider>();
        float height = PieceHeight(Mathf.Abs(piece));
        capsule.radius = 0.3f;
        capsule.height = height;
        capsule.center = Vector3.up * (height / 2);
        return new Piece { Body = body.transform, From = position, To = position };
    }

    private GameObject CreateModel(int piece)
    {
        int type = Mathf.Abs(piece);
        bool white = piece > 0;
        var body = new GameObject();
        GameObject prefab = set ? (white ? set.white : set.black)[type - 1] : null;
        if (prefab)
        {
            GameObject model = Instantiate(prefab, body.transform);
            model.transform.localPosition = Vector3.zero;
            model.transform.localScale *= set.scale;
            model.transform.localRotation = Quaternion.Euler(0, set.turn + (white ? 0 : 180), 0) * prefab.transform.localRotation;
            foreach (Collider unwanted in model.GetComponentsInChildren<Collider>())
                Destroy(unwanted);
            return body;
        }

        var made = new GameObject("Model", typeof(MeshFilter), typeof(MeshRenderer));
        made.transform.SetParent(body.transform, false);
        // From straight behind, a knight is just a thin slab, so turn it a bit.
        made.transform.localRotation = Quaternion.Euler(0, (white ? 0 : 180) + (type == 2 ? 50 : 0), 0);
        made.GetComponent<MeshFilter>().sharedMesh = meshes[type];
        made.GetComponent<MeshRenderer>().sharedMaterial = white ? whitePiece : blackPiece;
        return body;
    }

    private float PieceHeight(int type) => meshes[type].bounds.max.y;

    private void Remove(int square)
    {
        Destroy(pieces[square].Body.gameObject);
        pieces[square] = null;
    }

    private void ShowCaptured(int[] board)
    {
        foreach (GameObject piece in captured)
            Destroy(piece);
        captured.Clear();
        foreach (bool white in new[] { true, false })
        {
            List<int> lost = BoardChanges.Captured(board, white);
            for (int i = 0; i < lost.Count; i++)
            {
                GameObject piece = CreateModel(lost[i]);
                piece.name = "Captured";
                piece.transform.SetParent(transform, false);
                piece.transform.localScale = Vector3.one * 0.6f;
                float x = (5.1f + i / 8 * 0.5f) * (whiteIsNear ? 1 : -1), z = -3.6f + i % 8 * 0.48f;
                piece.transform.localPosition = white ? new Vector3(x, -0.3f, -z) : new Vector3(x, -0.3f, z);
                captured.Add(piece);
            }
        }
    }

    private void BuildBoard()
    {
        var root = new GameObject("Board").transform;
        root.SetParent(transform, false);
        Block(root, "Frame", new Vector3(0, -0.17f, 0), new Vector3(9.1f, 0.3f, 9.1f), frame);
        Block(root, "Table", new Vector3(0, -0.4f, 0), new Vector3(60, 0.2f, 60), table).GetComponent<Renderer>().shadowCastingMode =
            UnityEngine.Rendering.ShadowCastingMode.Off;

        Mesh disc = Disc(0.15f);
        for (int s = 0; s < 64; s++)
        {
            bool dark = (s % 8 + s / 8) % 2 == 0;
            Block(root, "Square " + NameOf(s), PositionOf(s) + Vector3.down * 0.1f, new Vector3(1, 0.2f, 1), dark ? darkSquare : lightSquare);

            var tint = GameObject.CreatePrimitive(PrimitiveType.Quad);
            Destroy(tint.GetComponent<Collider>());
            tint.name = "Tint " + NameOf(s);
            tint.transform.SetParent(root, false);
            tint.transform.SetLocalPositionAndRotation(PositionOf(s) + Vector3.up * 0.006f, Quaternion.Euler(90, 0, 0));
            tints[s] = tint.GetComponent<Renderer>();
            tints[s].sharedMaterial = highlight;
            tints[s].enabled = false;

            var dot = new GameObject("Dot " + NameOf(s), typeof(MeshFilter), typeof(MeshRenderer));
            dot.transform.SetParent(root, false);
            dot.transform.localPosition = PositionOf(s) + Vector3.up * 0.01f;
            dot.GetComponent<MeshFilter>().sharedMesh = disc;
            var renderer = dot.GetComponent<Renderer>();
            renderer.sharedMaterial = highlight;
            SetColor(renderer, new Color(0.1f, 0.45f, 0.25f, 0.75f));
            dot.SetActive(false);
            dots[s] = dot;
        }

        Font font = Resources.GetBuiltinResource<Font>("LegacyRuntime.ttf");
        foreach (char c in "abcdefgh12345678")
        {
            var label = new GameObject("Label " + c).AddComponent<TextMesh>();
            label.transform.SetParent(root, false);
            label.text = c.ToString();
            label.font = font;
            label.GetComponent<Renderer>().sharedMaterial = font.material;
            label.fontSize = 60;
            label.characterSize = 0.045f;
            label.anchor = TextAnchor.MiddleCenter;
            label.color = new Color(0.85f, 0.78f, 0.66f);
            labels.Add(label);
        }
        Face(true);
    }

    private static GameObject Block(Transform parent, string name, Vector3 position, Vector3 size, Material material)
    {
        var block = GameObject.CreatePrimitive(PrimitiveType.Cube);
        Destroy(block.GetComponent<Collider>()); // Squares are found by calculation instead.
        block.name = name;
        block.transform.SetParent(parent, false);
        block.transform.localPosition = position;
        block.transform.localScale = size;
        block.GetComponent<Renderer>().sharedMaterial = material;
        return block;
    }

    private void SetColor(Renderer renderer, Color color)
    {
        block.SetColor("_Color", color);
        renderer.SetPropertyBlock(block);
    }

    private static Mesh Disc(float radius)
    {
        const int corners = 32;
        var points = new Vector3[corners + 1];
        var colors = new Color[corners + 1];
        var triangles = new int[corners * 3];
        colors[corners] = Color.white;
        for (int i = 0; i < corners; i++)
        {
            colors[i] = Color.white;
            points[i] = Quaternion.Euler(0, 360f * i / corners, 0) * Vector3.forward * radius;
            triangles[i * 3] = corners;
            triangles[i * 3 + 1] = i;
            triangles[i * 3 + 2] = (i + 1) % corners;
        }
        return new Mesh { name = "Dot", vertices = points, colors = colors, triangles = triangles };
    }

    /// <summary>A short wooden knock: a low tone and a bit of noise that die out quickly.</summary>
    private void BuildSound()
    {
        const int rate = 44100;
        var random = new System.Random(1);
        var samples = new float[rate / 8];
        for (int i = 0; i < samples.Length; i++)
        {
            float t = i / (float)rate;
            float noise = (float)random.NextDouble() * 2 - 1;
            samples[i] = 0.5f * Mathf.Sin(2 * Mathf.PI * 190 * t) * Mathf.Exp(-45 * t) + 0.25f * noise * Mathf.Exp(-160 * t);
        }
        sound = gameObject.AddComponent<AudioSource>();
        sound.playOnAwake = false;
        sound.clip = AudioClip.Create("Knock", samples.Length, 1, rate, false);
        sound.clip.SetData(samples, 0);
    }

    private static string NameOf(int s) => $"{(char)('a' + s % 8)}{s / 8 + 1}";
}
