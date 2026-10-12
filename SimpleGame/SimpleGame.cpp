/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software under the What The Hell License.
This program is distributed WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Dependencies/glew.h"
#include "Dependencies/freeglut.h"
#include "Renderer.h"
#include "StoryGame.h"
#include "WorldMonitor.h"
#include "ProfileLog.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <iostream>

Renderer* g_Renderer = nullptr;
StoryGame g_Game;
WorldMonitor g_Monitor;
GameInput g_Input;
int g_MouseX = 640;
int g_MouseY = 360;
auto g_LastTick = std::chrono::steady_clock::now();
ProfileLog::Clock::time_point g_LastFrameStart;

void RenderScene()
{
	bool modal = g_Game.m_Journal || g_Game.m_Paused || g_Game.m_Choice || g_Game.m_Finished || !g_Game.m_Dialogue.empty();
	glutSetCursor(modal ? GLUT_CURSOR_INHERIT : GLUT_CURSOR_NONE);
	ProfileLog& profile = ProfileLog::Get();
	ProfileLog::Clock::time_point drawStart = ProfileLog::Clock::now();
	if (g_LastFrameStart != ProfileLog::Clock::time_point())
	{
		profile.Cpu("frame.interval", ProfileLog::Milliseconds(g_LastFrameStart, drawStart));
	}
	g_LastFrameStart = drawStart;
	g_Renderer->Draw(g_Game, g_Input.m_Aim, g_MouseX, g_MouseY);
	ProfileLog::Clock::time_point swapStart = ProfileLog::Clock::now();
	glutSwapBuffers();
	ProfileLog::Clock::time_point frameEnd = ProfileLog::Clock::now();
	const Renderer::FrameTimings& timings = g_Renderer->LastFrameTimings();
	double drawMs = ProfileLog::Milliseconds(drawStart, swapStart);
	profile.Cpu("frame.draw", drawMs);
	profile.Cpu("frame.swap", ProfileLog::Milliseconds(swapStart, frameEnd));
	profile.Cpu("render.scene_build", timings.buildSceneMs);
	profile.Cpu("render.scene_collect", timings.collectMs);
	profile.Cpu("render.world_submit", timings.worldDrawMs);
	profile.Cpu("render.post_submit", timings.postProcessMs);
	profile.Cpu("render.overlay_submit", timings.overlayMs);
	profile.Cpu("render.scene_cleanup", timings.cleanupMs);
	profile.Cpu("render.mesh_build", timings.meshBuildMs);
	profile.Cpu("render.stream_submit", timings.streamSubmitMs);
	profile.Cpu("render.text_build", timings.textBuildMs);
	profile.Cpu("render.other", (std::max)(0.0, drawMs - timings.buildSceneMs - timings.collectMs
		- timings.worldDrawMs - timings.postProcessMs - timings.overlayMs - timings.cleanupMs));
	profile.Gauge("render.visible_entries", static_cast<double>(timings.worldEntries));
	profile.Gauge("render.draw_calls", g_Renderer->LastDrawCalls());
	profile.Gauge("game.world_minute", g_Game.World().MinutesOfDay());
	profile.Gauge("game.karma", g_Game.World().Karma());
	profile.Gauge("game.security", g_Game.World().Security());
	profile.Gauge("game.bag_holder", static_cast<double>(static_cast<int>(g_Game.World().Bag())));
	profile.Gauge("game.world_version", g_Game.m_WorldVersion);
	profile.Gauge("render.width_px", g_Renderer->WindowWidth());
	profile.Gauge("render.height_px", g_Renderer->WindowHeight());
	profile.Gauge("world.obstacles", static_cast<double>(g_Game.m_Obstacles.size()));
	profile.Gauge("world.enemies", static_cast<double>(g_Game.m_Enemies.size()));
	profile.Gauge("world.residents", static_cast<double>(g_Game.m_Residents.size()));
	profile.Gauge("world.effects", static_cast<double>(g_Game.m_Effects.size()));
	profile.EndFrame();
}

void Tick(int)
{
	auto now = std::chrono::steady_clock::now();
	float dt = (std::min)(0.05f, std::chrono::duration<float>(now - g_LastTick).count());
	g_LastTick = now;
	g_Input.m_Target = g_Renderer->ScreenToWorld(g_MouseX, g_MouseY, g_Game.m_Player.m_Position);
	g_Input.m_Run = (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0;
	{
		ProfileLog::Scope update("game.update");
		g_Game.Update(dt, g_Input);
	}
	g_Monitor.Tick(g_Game);
	ProfileLog::Get().Count("game.update_calls");
	glutPostRedisplay();
	glutTimerFunc(16, Tick, 0);
}

void MouseInput(int button, int state, int x, int y)
{
	g_MouseX = x;
	g_MouseY = y;
	if (button == GLUT_LEFT_BUTTON)
	{
		g_Input.m_Fire = state == GLUT_DOWN;
	}
	if (button == GLUT_RIGHT_BUTTON)
	{
		g_Input.m_Aim = state == GLUT_DOWN;
	}
}

void MouseMove(int x, int y)
{
	g_MouseX = x;
	g_MouseY = y;
}

void KeyInput(unsigned char key, int, int)
{
	key = static_cast<unsigned char>(std::tolower(key));
	if (!g_Input.m_Keys[key])
	{
		g_Game.Press(key);
	}
	g_Input.m_Keys[key] = true;
}

void KeyRelease(unsigned char key, int, int)
{
	g_Input.m_Keys[static_cast<unsigned char>(std::tolower(key))] = false;
}

void Resize(int width, int height)
{
	g_Renderer->Resize(width, height);
}

void Entry(int state)
{
	if (state == GLUT_LEFT)
	{
		g_Input = GameInput();
	}
}

int main(int argc, char** argv)
{
	glutInit(&argc, argv);
	glutInitContextVersion(3, 3);
	glutInitContextProfile(GLUT_CORE_PROFILE);
	glutInitDisplayMode(GLUT_DEPTH | GLUT_DOUBLE | GLUT_RGBA);
	glutInitWindowSize(1280, 800);
	glutCreateWindow("Sinhang / Living City");
	glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_GLUTMAINLOOP_RETURNS);
	glewExperimental = GL_TRUE;
	if (glewInit() != GLEW_OK || !GLEW_VERSION_3_3)
	{
		std::cerr << "OpenGL 3.3 core support is required.\n";
		glutDestroyWindow(glutGetWindow());
		return 1;
	}
	// Some GLEW releases probe legacy extension state during initialization.
	while (glGetError() != GL_NO_ERROR)
	{
	}
	GLint profile = 0;
	glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &profile);
	if ((profile & GL_CONTEXT_CORE_PROFILE_BIT) == 0)
	{
		std::cerr << "An OpenGL core profile context is required.\n";
		glutDestroyWindow(glutGetWindow());
		return 1;
	}
	g_Renderer = new Renderer(1280, 800);
	if (!g_Renderer->IsInitialized())
	{
		std::cerr << "OpenGL 3.3 renderer initialization failed. See shader/resource errors above.\n";
		delete g_Renderer;
		glutDestroyWindow(glutGetWindow());
		return 1;
	}
	g_Monitor.Start();
	glutIgnoreKeyRepeat(1);
	glutDisplayFunc(RenderScene);
	glutReshapeFunc(Resize);
	glutKeyboardFunc(KeyInput);
	glutKeyboardUpFunc(KeyRelease);
	glutMouseFunc(MouseInput);
	glutMotionFunc(MouseMove);
	glutPassiveMotionFunc(MouseMove);
	glutEntryFunc(Entry);
	glutTimerFunc(16, Tick, 0);
	glutMainLoop();
	g_Monitor.Stop();
	delete g_Renderer;
	return 0;
}
