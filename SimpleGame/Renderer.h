#pragma once

#include <GL/glew.h>
#include "TutorialGame.h"
#include "SceneGraph.h"
#include "TextFont.h"
#include <chrono>
#include <array>
#include <map>
#include <tuple>

class Renderer
{
public:
	struct FrameTimings
	{
		double buildSceneMs = 0;
		double collectMs = 0;
		double worldDrawMs = 0;
		double postProcessMs = 0;
		double overlayMs = 0;
		double cleanupMs = 0;
		double meshBuildMs = 0;
		double streamSubmitMs = 0;
		double textBuildMs = 0;
		size_t worldEntries = 0;
	};

	Renderer(int windowSizeX, int windowSizeY);
	~Renderer();
	bool IsInitialized() const;
	void Resize(int width, int height);
	void ZoomCamera(double steps);
	void Draw(const TutorialGame& game, bool aiming, int mouseX, int mouseY);
	Vec2 ScreenToWorld(int x, int y, Vec2 center) const;
	const FrameTimings& LastFrameTimings() const { return m_FrameTimings; }
	unsigned int LastDrawCalls() const { return m_LastDrawCalls + m_LastTextDrawCalls; }
	int WindowWidth() const { return m_WindowSizeX; }
	int WindowHeight() const { return m_WindowSizeY; }

private:
	enum class Primitive { Quads, Fan, Strip, Lines, Points };
	struct MeshVertex
	{
		float x;
		float y;
		float z;
		float u;
		float v;
		float r;
		float g;
		float b;
		float a;
	};
	using Matrix = std::array<float, 16>;
	static Matrix Identity();
	static Matrix Multiply(const Matrix& left, const Matrix& right);
	void CreatePipeline();
	void LoadTextFont();
	void BeginMesh(Primitive primitive);
	void Vertex(float x, float y, float z = 0);
	void Uv(float u, float v);
	void Tint(float r, float g, float b, float a = 1);
	void SubmitMesh();
	void SubmitVertices(const std::vector<MeshVertex>& vertices, const Matrix& transform, bool text = false);
	void DrawLabel(float x, float y, float z, const std::string& text);
	void DrawLabel(float x, float y, float z, const std::string& text, float maxWidth);
	void UseShader(GLuint program);
	void BindCurrentTexture();
	void BindVertexStream(GLuint vertexArray, GLuint vertexBuffer);
	void PushTransform();
	void PopTransform();
	void ResetTransform();
	void Translate(float x, float y, float z);
	void Rotate(float degrees, float x, float y, float z);
	void SetProjection(float left, float right, float bottom, float top, float nearPlane, float farPlane);
	void StrokeWidth(float width) { m_StrokeWidth = width; }
	void PointSize(float size) { m_PointSize = size; }
	Matrix m_Projection = Identity();
	Matrix m_Transform = Identity();
	std::vector<Matrix> m_TransformStack;
	std::vector<MeshVertex> m_Mesh;
	std::vector<MeshVertex> m_Triangles;
	MeshVertex m_Vertex = { 0, 0, 0, 0, 0, 1, 1, 1, 1 };
	Primitive m_Primitive = Primitive::Quads;
	float m_StrokeWidth = 1;
	float m_PointSize = 1;
	GLuint m_VertexArray = 0;
	GLuint m_VertexBuffer = 0;
	size_t m_StreamCapacityBytes = 0;
	size_t m_StreamUsedBytes = 0;
	GLuint m_StaticVertexArray = 0;
	GLuint m_StaticVertexBuffer = 0;
	GLuint m_BoundVertexArray = 0;
	GLuint m_BoundArrayBuffer = 0;
	GLuint m_SurfaceShader = 0;
	GLuint m_ActiveShader = 0;
	GLuint m_Texture = 0;
	GLuint m_BoundTexture = 0;
	TextFont m_TextFont;
	std::vector<TextFont::Placement> m_TextPlacements;
	GLint m_SurfaceMvpUniform = -1;
	GLint m_EnvironmentMvpUniform = -1;
	GLint m_EnvironmentTimeUniform = -1;
	GLint m_EnvironmentFireUniform = -1;
	GLint m_TextureUniform = -1;
	GLint m_TexturedUniform = -1;
	GLint m_FontUniform = -1;
	// Count application submissions, not driver-internal GPU batches.
	unsigned int m_DrawCalls = 0;
	unsigned int m_TextDrawCalls = 0;
	unsigned int m_LastDrawCalls = 0;
	unsigned int m_LastTextDrawCalls = 0;
	unsigned int m_FpsFrames = 0;
	double m_Fps = 0;
	bool m_HasFrame = false;
	FrameTimings m_FrameTimings;
	std::chrono::steady_clock::time_point m_FpsStart;
	enum Material { Grass, Asphalt, Concrete, Brick, Roof, Water, Wood, MaterialCount };
	struct TerrainBatch
	{
		int m_Material = -1;
		SceneRect m_Bounds;
		std::vector<MeshVertex> m_Vertices;
		GLint m_First = 0;
		GLsizei m_Count = 0;
	};
	struct TerrainEllipse
	{
		float x;
		float y;
		float z;
		float rx;
		float ry;
		float r;
		float g;
		float b;
		float alpha;
	};
	static const int CellColumns = 10;
	static const int CellRows = 8;
	std::vector<TerrainBatch> m_TerrainBatches;
	std::map<std::tuple<int, int, int>, size_t> m_TerrainBatchLookup;
	std::vector<TerrainEllipse> m_TerrainEllipses;
	std::array<Actor*, CellColumns * CellRows> m_StaticCells = {};
	std::array<Actor*, CellColumns * CellRows> m_DynamicCells = {};
	std::vector<Actor*> m_ObstacleBodies;
	const TutorialGame* m_BuiltGame = nullptr;
	unsigned int m_BuiltWorldVersion = 0;
	void BuildStaticScene(const TutorialGame& game);
	void UploadTerrainBatches();
	void SubmitTerrainBatch(const TerrainBatch& batch);
	enum GpuSection { GpuWorld, GpuPost, GpuOverlay, GpuSectionCount };
	static const int GpuQuerySlots = 4;
	GLuint m_GpuQueries[GpuSectionCount][GpuQuerySlots] = {};
	bool m_GpuPending[GpuSectionCount][GpuQuerySlots] = {};
	unsigned int m_GpuFrame = 0;
	void PollGpuTimers();
	bool BeginGpuTimer(GpuSection section);
	void EndGpuTimer(GpuSection section);
	void CreateMaterials();
	GLuint LoadShader(const char* vertex, const char* fragment);
	void LoadModels();
	std::vector<float> m_ModelVertices;
	GLuint m_EnvironmentShader = 0;
	void ReleaseTarget();
	void PostProcess(float damage);
	void UseMaterial(int material);
	void Ground(float x, float y, float width, float depth, float r, float g, float b, float alpha = 1, float z = 0.02f);
	void Box(float x, float y, float width, float depth, float height, float r, float g, float b, float alpha = 1);
	void Ellipse(float x, float y, float z, float rx, float ry, float r, float g, float b, float alpha);
	void Shadow(float x, float y, float width, float depth, float height);
	void Building(const Obstacle& obstacle, float alpha);
	void Prop(const Obstacle& obstacle, float alpha);
	void Person(const Character& actor, float r, float g, float b, int weapon = 0);
	void Terrain(const TutorialGame& game);
	void Reservoir(const Obstacle& lake, float time);
	void Effect(const CombatEffect& effect);
	void Campfire(Vec2 position, float time);
	void EnvironmentEffect(const Obstacle& obstacle, bool firstLevel, float time);
	void BuildScene(const TutorialGame& game);
	void RenderScene(SceneGraph& scene, const SceneView& view);
	Actor& AddDrawable(Actor& parent, const Actor& source, SceneRect bounds, float height, ScenePass pass, std::function<void()> draw);
	Actor& AddPart(Actor& parent, const Actor& source, SceneRect bounds, float height, ScenePass pass, std::function<void()> draw);
	void QueueGround(int material, float x, float y, float width, float depth, float r, float g, float b, float alpha = 1, float z = 0.02f);
	void QueueEllipse(float x, float y, float z, float rx, float ry, float r, float g, float b, float alpha);
	SceneGraph m_Scene;
	SceneGraph m_Overlay;
	Actor* m_TerrainRoot = nullptr;
	bool OccludesPlayer(const Obstacle& obstacle, Vec2 player) const;
	void Text(float x, float y, const std::string& text, float r = 0.87f, float g = 0.9f, float b = 0.92f);
	void Panel(float x, float y, float width, float height);
	void Hud(const TutorialGame& game, bool aiming);
	void Crosshair(const TutorialGame& game, bool aiming, int x, int y);
	int m_WindowSizeX = 1;
	int m_WindowSizeY = 1;
	float BaseCameraScale() const;
	float CameraScale() const;
	static constexpr float MinimumZoom = 0.75f;
	static constexpr float MaximumZoom = 1.8f;
	float m_CameraZoom = 1.3f;
	GLuint m_Materials[MaterialCount] = {};
	GLuint m_Framebuffer = 0;
	GLuint m_SceneTexture = 0;
	GLuint m_DepthBuffer = 0;
	GLuint m_PostShader = 0;
	GLint m_SceneUniform = -1;
	GLint m_TexelUniform = -1;
	GLint m_DamageUniform = -1;
	bool m_PostReady = false;
	std::vector<float> m_Opacity;
	float m_LastSceneTime = 0;
};
