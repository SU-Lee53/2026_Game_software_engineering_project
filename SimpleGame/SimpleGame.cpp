/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software under the What The Hell License.
This program is distributed WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#include "Dependencies/glew.h"
#include "Dependencies/freeglut.h"
#include "Renderer.h"
#include "TutorialGame.h"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <iostream>

Renderer* g_Renderer = nullptr;
TutorialGame g_Game;
GameInput g_Input;
int g_MouseX = 640;
int g_MouseY = 360;
auto g_LastTick = std::chrono::steady_clock::now();

void RenderScene()
{
	bool modal = g_Game.m_Journal || g_Game.m_Paused || g_Game.m_Choice || g_Game.m_Finished || !g_Game.m_Dialogue.empty();
	glutSetCursor(modal ? GLUT_CURSOR_INHERIT : GLUT_CURSOR_NONE);
	g_Renderer->Draw(g_Game, g_Input.m_Aim, g_MouseX, g_MouseY);
	glutSwapBuffers();
}

void Tick(int)
{
	auto now = std::chrono::steady_clock::now();
	float dt = (std::min)(0.05f, std::chrono::duration<float>(now - g_LastTick).count());
	g_LastTick = now;
	g_Input.m_Target = g_Renderer->ScreenToWorld(g_MouseX, g_MouseY, g_Game.m_Player.m_Position);
	g_Input.m_Run = (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0;
	g_Game.Update(dt, g_Input);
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
	g_Game.StartLevel();
	glutInit(&argc, argv);
	glutInitContextVersion(3, 3);
	glutInitContextProfile(GLUT_CORE_PROFILE);
	glutInitDisplayMode(GLUT_DEPTH | GLUT_DOUBLE | GLUT_RGBA);
	glutInitWindowSize(1280, 800);
	glutCreateWindow("Sinhang / Level 1 - Hunting Grounds");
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
	delete g_Renderer;
	return 0;
}
