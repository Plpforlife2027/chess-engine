using UnityEngine;
using UnityEngine.InputSystem;

/// <summary>Looks at the board from the player's side. Drag with the right button to look around, scroll to zoom.</summary>
[RequireComponent(typeof(Camera))]
public sealed class OrbitCamera : MonoBehaviour
{
    private float yaw, targetYaw;
    private float pitch = 52, targetPitch = 52;
    private float distance = 13, targetDistance = 13;

    public void LookFrom(bool white)
    {
        targetYaw = white ? 0 : 180;
        targetPitch = 52;
        targetDistance = 13;
    }

    private void LateUpdate()
    {
        if (Mouse.current != null)
        {
            if (Mouse.current.rightButton.isPressed)
            {
                Vector2 drag = Mouse.current.delta.ReadValue();
                targetYaw += drag.x * 0.25f;
                targetPitch = Mathf.Clamp(targetPitch - drag.y * 0.2f, 15, 88);
            }
            targetDistance = Mathf.Clamp(targetDistance - Mathf.Clamp(Mouse.current.scroll.ReadValue().y, -1, 1) * 0.8f, 7, 20);
        }

        float follow = 1 - Mathf.Exp(-9 * Time.deltaTime); // The same speed at any frame rate.
        yaw = Mathf.Lerp(yaw, targetYaw, follow);
        pitch = Mathf.Lerp(pitch, targetPitch, follow);
        distance = Mathf.Lerp(distance, targetDistance, follow);
        Quaternion turn = Quaternion.Euler(pitch, yaw, 0);
        // Aim a bit to the side, so the panel on the left doesn't cover the board.
        Vector3 center = turn * Vector3.left * 1.4f + Vector3.down * 0.2f;
        transform.SetPositionAndRotation(center + turn * Vector3.back * distance, turn);
    }
}
