using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// Makes the chess pieces in code, so the game needs no downloaded models.
/// Most pieces are an outline spun around its middle, like on a lathe. One
/// square of the board is 1 unit wide, and pieces face +z.
/// </summary>
public static class PieceMeshes
{
    private const int Segments = 32;

    /// <summary>1 pawn, 2 knight, 3 bishop, 4 rook, 5 queen, 6 king.</summary>
    public static Mesh Create(int type)
    {
        var shape = new Shape();
        switch (type)
        {
            case 1: Pawn(shape); break;
            case 2: Knight(shape); break;
            case 3: Bishop(shape); break;
            case 4: Rook(shape); break;
            case 5: Queen(shape); break;
            default: King(shape); break;
        }
        return shape.ToMesh();
    }

    private static void Pawn(Shape shape)
    {
        var outline = Base(0.28f);
        outline.AddRange(new[] { P(0.12f, 0.24f), P(0.09f, 0.42f), P(0.17f, 0.45f), P(0.17f, 0.49f), P(0.09f, 0.52f) });
        Arc(outline, 0.63f, 0.15f, -50, 90);
        shape.Lathe(outline);
    }

    private static void Rook(Shape shape)
    {
        var outline = Base(0.33f);
        outline.AddRange(new[] { P(0.20f, 0.26f), P(0.17f, 0.62f), P(0.24f, 0.68f), P(0.24f, 0.82f), P(0.16f, 0.82f), P(0.16f, 0.76f), P(0, 0.76f) });
        shape.Lathe(outline);
        for (int i = 0; i < 6; i++)
        {
            var turn = Quaternion.Euler(0, i * 60, 0);
            shape.Box(turn * new Vector3(0, 0.86f, 0.2f), new Vector3(0.13f, 0.1f, 0.075f), turn);
        }
    }

    private static void Bishop(Shape shape)
    {
        var outline = Base(0.31f);
        outline.AddRange(new[] { P(0.14f, 0.26f), P(0.09f, 0.62f), P(0.19f, 0.66f), P(0.19f, 0.70f), P(0.09f, 0.73f),
            P(0.145f, 0.80f), P(0.16f, 0.87f), P(0.14f, 0.96f), P(0.09f, 1.05f), P(0.03f, 1.11f) });
        Arc(outline, 1.14f, 0.045f, -40, 90);
        shape.Lathe(outline);
    }

    private static void Queen(Shape shape)
    {
        var outline = Base(0.35f);
        outline.AddRange(new[] { P(0.17f, 0.27f), P(0.10f, 0.80f), P(0.21f, 0.84f), P(0.21f, 0.88f), P(0.11f, 0.92f),
            P(0.14f, 1.05f), P(0.21f, 1.20f), P(0.17f, 1.20f), P(0.12f, 1.15f), P(0.05f, 1.22f) });
        Arc(outline, 1.27f, 0.06f, -40, 90);
        shape.Lathe(outline);
        for (int i = 0; i < 8; i++)
        {
            var ball = new List<Vector2>();
            Arc(ball, 0, 0.042f, -90, 90);
            shape.Lathe(ball, Quaternion.Euler(0, i * 45, 0) * new Vector3(0, 1.215f, 0.19f), 12);
        }
    }

    private static void King(Shape shape)
    {
        var outline = Base(0.36f);
        outline.AddRange(new[] { P(0.18f, 0.27f), P(0.11f, 0.86f), P(0.22f, 0.90f), P(0.22f, 0.95f), P(0.12f, 0.99f),
            P(0.15f, 1.12f), P(0.20f, 1.26f), P(0.17f, 1.30f), P(0.05f, 1.36f), P(0, 1.36f) });
        shape.Lathe(outline);
        shape.Box(new Vector3(0, 1.46f, 0), new Vector3(0.065f, 0.24f, 0.065f), Quaternion.identity);
        shape.Box(new Vector3(0, 1.48f, 0), new Vector3(0.19f, 0.065f, 0.065f), Quaternion.identity);
    }

    private static void Knight(Shape shape)
    {
        var bottom = Base(0.32f);
        bottom.Add(P(0, 0.2f));
        shape.Lathe(bottom);
        shape.Extrude(new[]
        {
            P(-0.22f, 0.17f), P(0.21f, 0.17f), P(0.19f, 0.34f), P(0.07f, 0.56f), P(0.15f, 0.61f), P(0.27f, 0.57f), P(0.34f, 0.63f),
            P(0.33f, 0.73f), P(0.16f, 0.93f), P(0.11f, 0.99f), P(0.05f, 1.11f), P(-0.01f, 0.99f), P(-0.13f, 0.93f), P(-0.24f, 0.73f), P(-0.28f, 0.46f),
        }, 0.14f);
    }

    private static Vector2 P(float radius, float height) => new Vector2(radius, height);

    /// <summary>The foot that every piece stands on.</summary>
    private static List<Vector2> Base(float radius) => new List<Vector2>
    {
        P(radius, 0), P(radius, 0.07f), P(radius - 0.03f, 0.10f), P(radius - 0.03f, 0.13f), P(radius - 0.09f, 0.18f),
    };

    private static void Arc(List<Vector2> outline, float centerHeight, float radius, float fromDegrees, float toDegrees)
    {
        const int steps = 10;
        for (int i = 0; i <= steps; i++)
        {
            float angle = Mathf.Lerp(fromDegrees, toDegrees, i / (float)steps) * Mathf.Deg2Rad;
            outline.Add(P(Mathf.Max(0, radius * Mathf.Cos(angle)), centerHeight + radius * Mathf.Sin(angle)));
        }
    }

    /// <summary>Collects triangles, and turns each one so that it faces outwards.</summary>
    private sealed class Shape
    {
        private readonly List<Vector3> points = new List<Vector3>();
        private readonly List<Vector3> normals = new List<Vector3>();
        private readonly List<int> triangles = new List<int>();

        public Mesh ToMesh()
        {
            var mesh = new Mesh { name = "Piece" };
            mesh.SetVertices(points);
            mesh.SetNormals(normals);
            mesh.SetTriangles(triangles, 0);
            return mesh;
        }

        public void Lathe(List<Vector2> outline, Vector3 center = default, int segments = Segments)
        {
            Vector2 Facing(int i)
            {
                Vector2 along = outline[i + 1] - outline[i];
                return new Vector2(along.y, -along.x).normalized;
            }

            for (int i = 0; i + 1 < outline.Count; i++)
            {
                Vector2 facing = Facing(i), low = facing, high = facing;
                // Soften gentle bends, so curves look round, but keep sharp edges sharp.
                if (i > 0 && Vector2.Angle(Facing(i - 1), facing) < 40)
                    low = (Facing(i - 1) + facing).normalized;
                if (i + 2 < outline.Count && Vector2.Angle(Facing(i + 1), facing) < 40)
                    high = (Facing(i + 1) + facing).normalized;

                for (int s = 0; s < segments; s++)
                {
                    var a = Quaternion.Euler(0, 360f * s / segments, 0);
                    var b = Quaternion.Euler(0, 360f * (s + 1) / segments, 0);
                    Quad(center + a * outline[i], center + b * outline[i], center + b * outline[i + 1], center + a * outline[i + 1],
                        a * low, b * low, b * high, a * high);
                }
            }
        }

        public void Box(Vector3 center, Vector3 size, Quaternion turn)
        {
            foreach (var side in new[] { Vector3.right, Vector3.left, Vector3.up, Vector3.down, Vector3.forward, Vector3.back })
            {
                var u = new Vector3(side.y, side.z, side.x);
                var v = Vector3.Cross(side, u);
                Vector3 Corner(int x, int y) => center + turn * Vector3.Scale(size / 2, side + u * x + v * y);
                Vector3 normal = turn * side;
                Quad(Corner(-1, -1), Corner(1, -1), Corner(1, 1), Corner(-1, 1), normal, normal, normal, normal);
            }
        }

        /// <summary>Gives a flat outline thickness, with slanted edges.</summary>
        public void Extrude(Vector2[] outline, float halfWidth)
        {
            Vector2 middle = Vector2.zero;
            foreach (Vector2 p in outline)
                middle += p / outline.Length;

            for (int side = -1; side <= 1; side += 2)
            {
                Vector3 Outer(int i) => new Vector3(side * halfWidth * 0.6f, outline[i].y, outline[i].x);
                Vector3 Inner(int i)
                {
                    Vector2 p = Vector2.Lerp(middle, outline[i], 0.86f);
                    return new Vector3(side * halfWidth, p.y, p.x);
                }

                foreach (var (a, b, c) in Triangulate(outline))
                {
                    Vector3 normal = Vector3.right * side;
                    Triangle(Inner(a), Inner(b), Inner(c), normal, normal, normal);
                }
                for (int i = 0; i < outline.Length; i++)
                {
                    int next = (i + 1) % outline.Length;
                    Vector2 along = outline[next] - outline[i];
                    var outwards = new Vector3(0, -along.x, along.y).normalized;
                    Vector3 slanted = (outwards + Vector3.right * side).normalized;
                    Quad(Outer(i), Outer(next), Inner(next), Inner(i), slanted, slanted, slanted, slanted);
                    if (side == 1)
                    {
                        var across = Vector3.right * (2 * halfWidth * 0.6f);
                        Quad(Outer(i), Outer(next), Outer(next) - across, Outer(i) - across, outwards, outwards, outwards, outwards);
                    }
                }
            }
        }

        /// <summary>Splits an outline into triangles by cutting off one corner at a time ("ear clipping").</summary>
        private static IEnumerable<(int, int, int)> Triangulate(Vector2[] outline)
        {
            static float Turn(Vector2 a, Vector2 b, Vector2 c) => (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);

            var left = new List<int>();
            for (int i = 0; i < outline.Length; i++)
                left.Add(i);
            while (left.Count > 2)
            {
                bool cut = false;
                for (int i = 0; i < left.Count && !cut; i++)
                {
                    int a = left[(i + left.Count - 1) % left.Count], b = left[i], c = left[(i + 1) % left.Count];
                    if (Turn(outline[a], outline[b], outline[c]) <= 0)
                        continue; // This corner points inwards.
                    bool empty = true;
                    foreach (int p in left)
                        if (p != a && p != b && p != c && Turn(outline[a], outline[b], outline[p]) >= 0 &&
                            Turn(outline[b], outline[c], outline[p]) >= 0 && Turn(outline[c], outline[a], outline[p]) >= 0)
                            empty = false;
                    if (!empty)
                        continue;
                    yield return (a, b, c);
                    left.RemoveAt(i);
                    cut = true;
                }
                if (!cut)
                    yield break; // Only if the outline crosses itself.
            }
        }

        private void Quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 na, Vector3 nb, Vector3 nc, Vector3 nd)
        {
            Triangle(a, b, c, na, nb, nc);
            Triangle(a, c, d, na, nc, nd);
        }

        private void Triangle(Vector3 a, Vector3 b, Vector3 c, Vector3 na, Vector3 nb, Vector3 nc)
        {
            Vector3 face = Vector3.Cross(b - a, c - a);
            if (face.sqrMagnitude < 1e-12f)
                return; // At the tip of a piece, where the circle is a point.
            if (Vector3.Dot(face, na + nb + nc) < 0)
                (b, c, nb, nc) = (c, b, nc, nb);
            foreach (var (point, normal) in new[] { (a, na), (b, nb), (c, nc) })
            {
                triangles.Add(points.Count);
                points.Add(point);
                normals.Add(normal);
            }
        }
    }
}
