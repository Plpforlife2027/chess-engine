using UnityEngine;

/// <summary>
/// Models to use instead of the ones made in code, for example from the Asset
/// Store. The game looks for one called "PieceSet" in a Resources folder, and
/// does without if there is none.
/// </summary>
public sealed class PieceSet : ScriptableObject
{
    [Tooltip("Pawn, knight, bishop, rook, queen, king.")]
    public GameObject[] white = new GameObject[6];
    public GameObject[] black = new GameObject[6];

    [Tooltip("Makes the models fit: a square of the board is 1 unit wide.")]
    public float scale = 1;

    [Tooltip("Turns the models so that they face +z.")]
    public float turn;
}
