#pragma once

#include "Dependencies/glew.h"
#include "TutorialGame.h"
#include "SceneGraph.h"
#include <chrono>
#include <array>

class Renderer
{
public:
	Renderer(int windowSizeX, int windowSizeY);
	~Renderer();
	bool IsInitialized() const;
	void Resize(int width, int height);
	void Draw(const TutorialGame& game, bool aiming, int mouseX, int mouseY);
	Vec2 ScreenToWorld(int x, int y, Vec2 center) const;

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
	void CreateFontAtlas();
	void BeginMesh(Primitive primitive);
	void Vertex(float x, float y, float z = 0);
	void Uv(float u, float v);
	void Tint(float r, float g, float b, float a = 1);
	void SubmitMesh();
	void SubmitVertices(const std::vector<MeshVertex>& vertices, const Matrix& transform, bool text = false);
	void DrawLabel(float x, float y, float z, const std::string& text);
	void UseShader(GLuint program);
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
	GLuint m_SurfaceShader = 0;
	GLuint m_ActiveShader = 0;
	GLuint m_Texture = 0;
	GLuint m_FontTexture = 0;
	int m_FontAscent = 12;
	GLint m_SurfaceMvpUniform = -1;
	GLint m_EnvironmentMvpUniform = -1;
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
	std::chrono::steady_clock::time_point m_FpsStart;
	enum Material { Grass, Asphalt, Concrete, Brick, Roof, Water, Wood, MaterialCount };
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
	float m_Scale = 9;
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
