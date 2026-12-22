using System.IO;
using UnityEditor;
using UnityEditor.Build.Reporting;
using UnityEditor.SceneManagement;
using UnityEngine;

/// <summary>Makes the scene, its materials and the Windows build from code, from the Chess menu or the command line.</summary>
public static class ChessProjectSetup
{
    private const string ScenePath = "Assets/Scenes/Main.unity";
    private const string BuildPath = "Build/Chess.exe";

    [MenuItem("Chess/Create Main Scene")]
    public static void CreateScene()
    {
        PlayerSettings.colorSpace = ColorSpace.Linear;
        PlayerSettings.companyName = "Benny Lizardo";
        PlayerSettings.productName = "Chess";
        PlayerSettings.fullScreenMode = FullScreenMode.Windowed;
        PlayerSettings.defaultScreenWidth = 1600;
        PlayerSettings.defaultScreenHeight = 900;
        PlayerSettings.resizableWindow = true;
        QualitySettings.antiAliasing = 8;
        QualitySettings.shadowDistance = 40;
        QualitySettings.shadowResolution = ShadowResolution.VeryHigh;
        QualitySettings.shadows = ShadowQuality.All;

        Material white = SaveMaterial("White piece", new Color(0.93f, 0.86f, 0.72f), 0.55f);
        Material black = SaveMaterial("Black piece", new Color(0.085f, 0.07f, 0.065f), 0.6f);
        Material light = SaveMaterial("Light square", new Color(0.86f, 0.74f, 0.56f), 0.35f);
        Material dark = SaveMaterial("Dark square", new Color(0.36f, 0.20f, 0.12f), 0.35f);
        Material frame = SaveMaterial("Frame", new Color(0.15f, 0.085f, 0.055f), 0.3f);
        Material table = SaveMaterial("Table", new Color(0.13f, 0.22f, 0.21f), 0.1f);
        Material highlight = SaveMaterial("Highlight", Color.white, 0, "Sprites/Default");

        var scene = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
        RenderSettings.ambientMode = UnityEngine.Rendering.AmbientMode.Trilight;
        RenderSettings.ambientSkyColor = new Color(0.50f, 0.52f, 0.58f);
        RenderSettings.ambientEquatorColor = new Color(0.36f, 0.33f, 0.32f);
        RenderSettings.ambientGroundColor = new Color(0.16f, 0.12f, 0.10f);

        var cameraObject = new GameObject("Main Camera", typeof(Camera), typeof(AudioListener), typeof(OrbitCamera)) { tag = "MainCamera" };
        var camera = cameraObject.GetComponent<Camera>();
        camera.fieldOfView = 42;
        camera.clearFlags = CameraClearFlags.SolidColor;
        camera.backgroundColor = new Color(0.05f, 0.045f, 0.045f);

        var sun = new GameObject("Light").AddComponent<Light>();
        sun.type = LightType.Directional;
        sun.color = new Color(1f, 0.95f, 0.87f);
        sun.intensity = 1.15f;
        sun.shadows = LightShadows.Soft;
        sun.shadowStrength = 0.75f;
        sun.transform.rotation = Quaternion.Euler(52, -38, 0);

        var board = new GameObject("Chess board").AddComponent<BoardView>();
        board.SetMaterials(white, black, light, dark, frame, table, highlight);
        var match = new GameObject("Game").AddComponent<ChessMatch>();
        match.SetParts(board, cameraObject.GetComponent<OrbitCamera>());
        match.gameObject.AddComponent<ChessMenu>();
        match.gameObject.AddComponent<CommandLine>();

        Directory.CreateDirectory("Assets/Scenes");
        EditorSceneManager.SaveScene(scene, ScenePath);
        EditorBuildSettings.scenes = new[] { new EditorBuildSettingsScene(ScenePath, true) };
        AssetDatabase.SaveAssets();
        Debug.Log($"[Chess] created {ScenePath}");
    }

    [MenuItem("Chess/Build Windows Game")]
    public static void BuildWindows()
    {
        if (!File.Exists("Assets/Plugins/chess_plugin.dll"))
            throw new FileNotFoundException("Build the C++ engine first (see the README): chess_plugin.dll is missing.");
        if (!File.Exists(ScenePath))
            CreateScene();
        BuildReport report = BuildPipeline.BuildPlayer(new BuildPlayerOptions
        {
            scenes = new[] { ScenePath },
            locationPathName = BuildPath,
            target = BuildTarget.StandaloneWindows64,
        });
        Debug.Log($"[Chess] build {report.summary.result}: {report.summary.totalErrors} errors, {report.summary.totalSize / 1024 / 1024} MB, {BuildPath}");
        if (Application.isBatchMode)
            EditorApplication.Exit(report.summary.result == BuildResult.Succeeded ? 0 : 1);
    }

    private static Material SaveMaterial(string name, Color color, float smoothness, string shader = "Standard")
    {
        string path = $"Assets/Materials/{name}.mat";
        Directory.CreateDirectory("Assets/Materials");
        var material = AssetDatabase.LoadAssetAtPath<Material>(path);
        if (!material)
        {
            material = new Material(Shader.Find(shader));
            AssetDatabase.CreateAsset(material, path);
        }
        material.color = color;
        if (shader == "Standard")
            material.SetFloat("_Glossiness", smoothness);
        EditorUtility.SetDirty(material);
        return material;
    }
}
