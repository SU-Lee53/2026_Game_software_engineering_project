#pragma once

#include <GL/glew.h>
#include "StoryGame.h"
#include "SceneGraph.h"
#include "ResourcePack.h"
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
	void UpdateAimCamera(bool aiming, int mouseX, int mouseY, float dt);
	void ZoomCamera(double steps);
	void Draw(const TutorialGame& game, bool aiming, int mouseX, int mouseY);
	Vec2 ScreenToWorld(int x, int y, Vec2 player) const;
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
	void LoadWeaponIcons();
	void BeginMesh(Primitive primitive);
	void Vertex(float x, float y, float z = 0);
	void Uv(float u, float v);
	void Tint(float r, float g, float b, float a = 1);
	void SubmitMesh();
	void SubmitVertices(const std::vector<MeshVertex>& vertices, const Matrix& transform, bool text = false);
	void DrawLabel(float x, float y, float z, const std::string& text);
	void DrawLabel(float x, float y, float z, const std::string& text, float maxWidth, float glyphScale = 1);
	void UseShader(GLuint program);
	void BindCurrentTexture();
	void BindVertexStream(GLuint vertexArray, GLuint vertexBuffer);
	void PushTransform();
	void PopTransform();
	void ResetTransform();
	void Translate(float x, float y, float z);
	void Rotate(float degrees, float x, float y, float z);
	void Scale(float x, float y, float z);
	void CreateResourcePipeline();
	void BuildCityDetailMeshes();
	const ResourcePack::Model* CityModel(const std::string& name, float scale) const;
	std::vector<std::string> m_CityDetailModels;
	void ReleaseResourcePipeline();
	void Resource(const std::string& name, float x, float y, float z, float width, float depth, float height,
		float yaw = 0, float alpha = 1, float phase = 0);
	void Mechanism(const Obstacle& obstacle, bool open, float yaw, float alpha);
	const char* BuildingModel(const Obstacle& obstacle) const;
	float BuildingScale(const Obstacle& obstacle) const;
	float VisualHeight(const Obstacle& obstacle) const;
	struct StreetlightHead
	{
		Vec2 position;
		float height;
	};
	static StreetlightHead LampHead(const Obstacle& obstacle);
	std::vector<StreetlightHead> m_StreetlightHeads;
	// Two view-space lamp positions, each followed by its faded intensity.
	using CharacterLights = std::array<float, 8>;
	CharacterLights LightsForCharacter(Vec2 position) const;
	void SubmitResource(const ResourcePack::Model& model, const std::vector<Matrix>* bones = nullptr,
		float alpha = 1, float r = 1, float g = 1, float b = 1, float hitFlash = 0, const CharacterLights* lights = nullptr,
		const Vec2* rowHousePosition = nullptr);
	void SampleResourcePose(const ResourcePack::Model& model, const std::string& clip, float phase,
		std::vector<Matrix>& bones, Matrix& hand) const;
	struct PersonPose
	{
		Vec2 m_Position;
		Vec2 m_StepDirection = Vec2(0, 1); // Across and forward relative to aim.
		float m_Time = -1;
		float m_Phase = 0;
		float m_MoveBlend = 0;
		float m_RunBlend = 0;
		std::string m_Routine = "H_Idle";
		std::string m_PreviousRoutine = "H_Idle";
		float m_RoutineBlend = 1;
	};
	std::map<const Character*, PersonPose> m_PersonPoses;
	std::map<const Obstacle*, float> m_MechanismPoses;
	float m_ResourceDelta = 0;
	ResourcePack m_Resources;
	std::vector<MeshVertex> m_GroundTile;
	GLuint m_ResourceVertexArray = 0;
	GLuint m_ResourceVertexBuffer = 0;
	GLuint m_ResourceIndexBuffer = 0;
	GLuint m_ResourceTexture = 0;
	GLuint m_ResourceShader = 0;
	GLint m_ResourceMvpUniform = -1;
	GLint m_ResourceNormalUniform = -1;
	GLint m_ResourceBonesUniform = -1;
	GLint m_ResourceSkinnedUniform = -1;
	GLint m_ResourceTintUniform = -1;
	GLint m_HitFlashUniform = -1;
	GLint m_RowHouseWindowsUniform = -1;
	int m_CityAtlasLayer = -1;
	GLint m_PlayerCutawayUniform = -1;
	GLint m_CharacterLampsUniform = -1;
	GLint m_LampModelViewUniform = -1;
	GLint m_SunUniform = -1;
	GLint m_SkyUpUniform = -1;
	Vec2 m_ShadowCast;
	float m_Daylight = 1;
	float m_StreetlightIntensity = 1;
	void UpdateSunlight(int minutesOfDay);
	float m_ResourceTime = 0;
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
	GLuint m_WeaponIcons = 0;
	GLuint m_BoundTexture = 0;
	TextFont m_TextFont;
	std::vector<TextFont::Placement> m_TextPlacements;
	GLint m_SurfaceMvpUniform = -1;
	GLint m_EnvironmentMvpUniform = -1;
	GLint m_EnvironmentTimeUniform = -1;
	GLint m_EnvironmentEffectUniform = -1;
	GLint m_WaterBoundsUniform = -1;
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
	enum Material { CrosswalkPaint = -3, CenterlinePaint = -2, Grass = 0, Asphalt, Concrete, Brick, Roof, Water, Wood, MaterialCount };
	std::array<std::array<float, 3>, MaterialCount> m_MaterialScale = {};
	int m_CurrentMaterial = -1;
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
	static const int CellColumns = 35;
	static const int CellRows = 22;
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
	void CreateEffectGeometry();
	std::vector<float> m_CircleVertices;
	GLuint m_EnvironmentShader = 0;
	void CreateMultisampleTarget();
	void ReleaseMultisampleTarget();
	void ReleaseTarget();
	void PostProcess(float damage, int minutesOfDay);
	void UseMaterial(int material);
	void Ground(float x, float y, float width, float depth, float r, float g, float b, float alpha = 1, float z = 0.02f);
	void Ellipse(float x, float y, float z, float rx, float ry, float r, float g, float b, float alpha);
	void GroundRing(Vec2 center, float radius, float thickness, float z);
	void Shadow(Vec2 center, Vec2 size, float height, float yaw = 0, bool person = false);
	void Building(const Obstacle& obstacle, float alpha);
	void Prop(const Obstacle& obstacle, float alpha, const TutorialGame& game);
	void DrawScooter(const ScooterState& scooter);
	void Person(const Character& actor, float r, float g, float b, Weapon weapon = Weapon::Unarmed,
		const std::string& model = "H_Civilian", const std::string& routine = "H_Idle", float alpha = 1);
	void Terrain(const TutorialGame& game);
	void Reservoir(const Obstacle& lake);
	void DrawCan(Vec2 position, float z);
	void Effect(const CombatEffect& effect);
	void Campfire(Vec2 position, float time);
	void EnvironmentEffect(const Obstacle& obstacle, float time);
	void BeginPuffs();
	void Puff(Vec2 center, float z, float width, float height);
	void BuildScene(const TutorialGame& game, const Character* speaker);
	void RenderScene(SceneGraph& scene, const SceneView& view);
	Actor& AddDrawable(Actor& parent, const Actor& source, SceneRect bounds, float height, ScenePass pass, std::function<void()> draw);
	Actor& AddPart(Actor& parent, const Actor& source, SceneRect bounds, float height, ScenePass pass, std::function<void()> draw);
	void QueueGround(int material, float x, float y, float width, float depth, float r, float g, float b, float alpha = 1, float z = 0.02f, float yaw = 0, bool rounded = false, float laneOffset = 0);
	void QueueEllipse(float x, float y, float z, float rx, float ry, float r, float g, float b, float alpha);
	SceneGraph m_Scene;
	SceneGraph m_Overlay;
	Actor* m_TerrainRoot = nullptr;
	bool OccludesPlayer(const Obstacle& obstacle, Vec2 player) const;
	void Text(float x, float y, const std::string& text, float r = 0.87f, float g = 0.9f, float b = 0.92f);
	void Panel(float x, float y, float width, float height);
	void Hud(const TutorialGame& game, bool aiming, const StoryGame::ActionHint& hint);
	void ExplorationHud(const StoryGame& story, const StoryGame::ActionHint& hint);
	void DialogueHud(const StoryGame& story, const Character& speaker);
	void CargoJournalHud(const CargoManifest& cargo);
	void HudRect(float x, float y, float width, float height);
	void HudPlate(float x, float y, float width, float height);
	void RoundedHudRect(float x, float y, float width, float height, float radius);
	void Minimap(const StoryGame& game, float hudScale, const StoryObjective& objective);
	void WeaponWheel(const TutorialGame& game);
	Vec2 GroundToScreen(Vec2 point, Vec2 player) const;
	void DrawCanLanding(const StoryGame& story, Vec2 target);
	void DrawClueMarker(Vec2 player, const StoryObjective& objective);
	void Crosshair(const TutorialGame& game, bool aiming, int x, int y);
	int m_WindowSizeX = 1;
	int m_WindowSizeY = 1;
	float BaseCameraScale() const;
	float CameraScale() const;
	Vec2 CameraCenter(Vec2 player) const;
	Vec2 GroundOffset(float pixelsX, float pixelsY) const;
	Vec2 m_AimPan; // Fractions of the framebuffer width and height, positive right and down.
	static constexpr float MinimumZoom = 0.75f;
	static constexpr float MaximumZoom = 1.8f;
	float m_CameraZoom = 1.3f;
	GLuint m_Materials[MaterialCount] = {};
	GLuint m_Framebuffer = 0; // Single-sample color and depth textures for post processing.
	GLuint m_MultisampleFramebuffer = 0;
	GLuint m_MultisampleColor = 0;
	GLuint m_MultisampleDepth = 0;
	GLuint m_SceneTexture = 0;
	GLuint m_DepthTexture = 0;
	GLuint m_PostShader = 0;
	GLint m_SceneUniform = -1;
	GLint m_TexelUniform = -1;
	GLint m_DamageUniform = -1;
	GLint m_SolarTimeUniform = -1;
	GLint m_WorldToClipUniform = -1;
	GLint m_CloudTimeUniform = -1;
	bool m_PostReady = false;
	std::vector<float> m_Opacity;
	float m_LastSceneTime = 0;
};
