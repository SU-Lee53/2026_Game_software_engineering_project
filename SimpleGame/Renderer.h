#pragma once

#include "Dependencies/glew.h"
#include "TutorialGame.h"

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
	enum Material { Grass, Asphalt, Concrete, Brick, Roof, Water, Wood, MaterialCount };
	void CreateMaterials();
	GLuint LoadPostShader(const char* vertex = "PostProcess.vs", const char* fragment = "PostProcess.fs");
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
	void Person(const Actor& actor, float r, float g, float b, int weapon = 0);
	void Terrain(const TutorialGame& game);
	void Reservoir(const Obstacle& lake, float time);
	void Effects(const TutorialGame& game);
	bool OccludesPlayer(const Obstacle& obstacle, Vec2 player) const;
	bool Visible(const Obstacle& obstacle, Vec2 player) const;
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
