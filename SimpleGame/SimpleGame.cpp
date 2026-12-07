/*
Copyright 2022 Lee Taek Hee (Tech University of Korea)
This program is free software under the What The Hell License.
This program is distributed WITHOUT ANY WARRANTY.
*/
#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")
#include "Renderer.h"
#include "StoryGame.h"
#include "WorldMonitor.h"
#include "ProfileLog.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <memory>

Renderer* g_Renderer = nullptr;
StoryGame g_Game;
WorldMonitor g_Monitor;
GameInput g_Input;
std::array<unsigned char, GLFW_KEY_LAST + 1> g_ActiveKeys = {};
double g_CursorX = 640;
double g_CursorY = 360;
double g_AimCursorX = 640;
double g_AimCursorY = 360;
int g_MouseX = 640;
int g_MouseY = 360;
int g_FramebufferWidth = 0;
int g_FramebufferHeight = 0;
constexpr double WeaponWheelHoldSeconds = 0.2;
double g_WeaponWheelOpensAt = 0;
auto g_LastTick = std::chrono::steady_clock::now();
ProfileLog::Clock::time_point g_LastFrameStart;

void RenderScene(GLFWwindow* window)
{
	bool modal = g_Game.ModalOpen() || g_Game.WeaponWheelOpen();
	int cursorMode = modal ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_HIDDEN;
	if (glfwGetInputMode(window, GLFW_CURSOR) != cursorMode)
	{
		glfwSetInputMode(window, GLFW_CURSOR, cursorMode);
	}
	ProfileLog& profile = ProfileLog::Get();
	ProfileLog::Clock::time_point drawStart = ProfileLog::Clock::now();
	if (g_LastFrameStart != ProfileLog::Clock::time_point())
	{
		profile.Cpu("frame.interval", ProfileLog::Milliseconds(g_LastFrameStart, drawStart));
	}
	g_LastFrameStart = drawStart;
	g_Renderer->Draw(g_Game, g_Input.m_Aim, g_MouseX, g_MouseY);
	ProfileLog::Clock::time_point swapStart = ProfileLog::Clock::now();
	glfwSwapBuffers(window);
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

void Tick(GLFWwindow* window, std::chrono::steady_clock::time_point now)
{
	float dt = (std::min)(0.05f, std::chrono::duration<float>(now - g_LastTick).count());
	g_LastTick = now;
	const bool aimCamera = g_Input.m_Aim && !g_Game.ModalOpen() && !g_Game.WeaponWheelOpen() && !g_Game.Scooter().m_Ridden;
	g_Renderer->UpdateAimCamera(aimCamera, g_MouseX, g_MouseY, dt);
	g_Input.m_Target = g_Renderer->ScreenToWorld(g_MouseX, g_MouseY, g_Game.m_Player.m_Position);
	g_Input.m_Run = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
	{
		ProfileLog::Scope update("game.update");
		g_Game.Update(dt, g_Input);
	}
	g_Monitor.Tick(g_Game);
	ProfileLog::Get().Count("game.update_calls");
}

void MouseInput(GLFWwindow* window, int button, int action, int)
{
	glfwGetCursorPos(window, &g_CursorX, &g_CursorY);
	if (g_Game.WeaponWheelOpen())
	{
		return;
	}
	if (button == GLFW_MOUSE_BUTTON_LEFT)
	{
		g_Input.m_Fire = action == GLFW_PRESS;
	}
	if (button == GLFW_MOUSE_BUTTON_RIGHT)
	{
		g_Input.m_Aim = action == GLFW_PRESS;
	}
}

void MouseMove(GLFWwindow*, double x, double y)
{
	g_CursorX = x;
	g_CursorY = y;
}

void MouseScroll(GLFWwindow*, double, double y)
{
	if (!g_Game.WeaponWheelOpen())
	{
		g_Renderer->ZoomCamera(y);
	}
}

unsigned char GameKey(int key)
{
	switch (key)
	{
	case GLFW_KEY_ESCAPE: return 27;
	case GLFW_KEY_ENTER:
	case GLFW_KEY_KP_ENTER: return '\r';
	case GLFW_KEY_SPACE: return ' ';
	}

	// The numbered shortcuts also work on layouts with symbols on the number row.
	if (key >= GLFW_KEY_0 && key <= GLFW_KEY_9)
	{
		return static_cast<unsigned char>('0' + key - GLFW_KEY_0);
	}
	if (key >= GLFW_KEY_KP_0 && key <= GLFW_KEY_KP_9)
	{
		return static_cast<unsigned char>('0' + key - GLFW_KEY_KP_0);
	}

	// Use the active layout for the printable shortcuts such as WASD.
	const char* name = glfwGetKeyName(key, 0);
	if (!name || !name[0] || name[1])
	{
		return 0;
	}
	unsigned char character = static_cast<unsigned char>(name[0]);
	if (character >= 'A' && character <= 'Z')
	{
		return static_cast<unsigned char>(character - 'A' + 'a');
	}
	return character;
}

void UpdateViewportAndPointer(GLFWwindow* window);

void UpdateWeaponWheelHold(GLFWwindow* window)
{
	if (g_WeaponWheelOpensAt == 0)
	{
		return;
	}
	if (g_Game.ModalOpen() || g_Game.Scooter().m_Ridden)
	{
		g_WeaponWheelOpensAt = 0;
		return;
	}
	if (glfwGetTime() < g_WeaponWheelOpensAt)
	{
		return;
	}
	g_WeaponWheelOpensAt = 0;
	int width = 0;
	int height = 0;
	glfwGetWindowSize(window, &width, &height);
	if (width > 0 && height > 0 && g_Game.OpenWeaponWheel())
	{
		g_Game.CancelCanAim();
		glfwGetCursorPos(window, &g_AimCursorX, &g_AimCursorY);
		g_Input.m_Fire = false;
		g_Input.m_Aim = false;
		g_CursorX = width * 0.5;
		g_CursorY = height * 0.5;
		glfwSetCursorPos(window, g_CursorX, g_CursorY);
	}
}

void FinishWeaponWheel(GLFWwindow* window, bool equip)
{
	if (equip)
	{
		glfwGetCursorPos(window, &g_CursorX, &g_CursorY);
		UpdateViewportAndPointer(window);
	}
	g_Game.CloseWeaponWheel(equip);
	g_CursorX = g_AimCursorX;
	g_CursorY = g_AimCursorY;
	glfwSetCursorPos(window, g_CursorX, g_CursorY);
}

void KeyInput(GLFWwindow* window, int key, int, int action, int)
{
	if (key < 0 || key > GLFW_KEY_LAST || action == GLFW_REPEAT)
	{
		return;
	}
	if (g_Game.ModalOpen())
	{
		g_WeaponWheelOpensAt = 0;
	}
	if (key == GLFW_KEY_F1)
	{
		if (action == GLFW_PRESS)
		{
			g_Monitor.RequestOpenDashboard();
		}
		return;
	}
	if (key == GLFW_KEY_TAB)
	{
		if (g_Game.Scooter().m_Ridden) return;
		if (action == GLFW_PRESS && !g_Game.ModalOpen())
		{
			g_WeaponWheelOpensAt = glfwGetTime() + WeaponWheelHoldSeconds;
		}
		else if (action == GLFW_RELEASE)
		{
			if (g_Game.WeaponWheelOpen())
			{
				FinishWeaponWheel(window, true);
			}
			else if (glfwGetTime() < g_WeaponWheelOpensAt)
			{
				g_Game.EquipPreviousWeapon();
			}
			g_WeaponWheelOpensAt = 0;
		}
		return;
	}
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS && g_Game.WeaponWheelOpen())
	{
		FinishWeaponWheel(window, false);
		return;
	}
	unsigned char& activeKey = g_ActiveKeys[key];
	if (action == GLFW_PRESS)
	{
		activeKey = GameKey(key);
		if (activeKey && !g_Input.m_Keys[activeKey])
		{
			g_Input.m_Keys[activeKey] = true;
			if (!g_Game.WeaponWheelOpen())
			{
				UpdateViewportAndPointer(window);
				g_Input.m_Target = g_Renderer->ScreenToWorld(g_MouseX, g_MouseY, g_Game.m_Player.m_Position);
			}
			g_Game.Press(activeKey, g_Input);
			if (g_Game.ModalOpen())
			{
				g_Game.CancelCanAim();
				g_Game.CancelHealing();
			}
		}
	}
	else if (activeKey)
	{
		unsigned char releasedKey = activeKey;
		activeKey = 0;
		g_Input.m_Keys[releasedKey] =
			std::find(g_ActiveKeys.begin(), g_ActiveKeys.end(), releasedKey) != g_ActiveKeys.end();
		if (releasedKey == 'g' && !g_Input.m_Keys[releasedKey] && g_Game.AimingCan())
		{
			glfwGetCursorPos(window, &g_CursorX, &g_CursorY);
			UpdateViewportAndPointer(window);
			g_Game.ReleaseCan(g_Renderer->ScreenToWorld(g_MouseX, g_MouseY, g_Game.m_Player.m_Position));
		}
		if (releasedKey == 'q' && !g_Input.m_Keys[releasedKey])
		{
			g_Game.UpdateHealing(true);
		}
	}
}

void FramebufferSize(GLFWwindow*, int width, int height)
{
	g_FramebufferWidth = width;
	g_FramebufferHeight = height;
}

void ClearInput()
{
	g_Game.CancelCanAim();
	g_Game.CancelHealing();
	g_WeaponWheelOpensAt = 0;
	g_Game.CloseWeaponWheel(false);
	g_Input = GameInput();
	g_ActiveKeys.fill(0);
}

void CursorEnter(GLFWwindow*, int entered)
{
	if (!entered)
	{
		ClearInput();
	}
}

void WindowFocus(GLFWwindow*, int focused)
{
	if (!focused)
	{
		ClearInput();
	}
}

void UpdateViewportAndPointer(GLFWwindow* window)
{
	if (g_FramebufferWidth <= 0 || g_FramebufferHeight <= 0)
	{
		return;
	}
	if (g_FramebufferWidth != g_Renderer->WindowWidth() || g_FramebufferHeight != g_Renderer->WindowHeight())
	{
		g_Renderer->Resize(g_FramebufferWidth, g_FramebufferHeight);
	}
	int windowWidth = 0;
	int windowHeight = 0;
	glfwGetWindowSize(window, &windowWidth, &windowHeight);
	if (windowWidth > 0 && windowHeight > 0)
	{
		g_MouseX = static_cast<int>(g_CursorX * g_FramebufferWidth / windowWidth);
		g_MouseY = static_cast<int>(g_CursorY * g_FramebufferHeight / windowHeight);
		if (g_Game.WeaponWheelOpen())
		{
			g_Game.PointWeaponWheel(g_MouseX - g_FramebufferWidth * 0.5f, g_MouseY - g_FramebufferHeight * 0.5f,
				static_cast<float>((std::min)(g_FramebufferWidth, g_FramebufferHeight)));
		}
	}
}

namespace
{
	using TickClock = std::chrono::steady_clock;

	bool WaitForTickTimer(HANDLE timer, TickClock::time_point deadline)
	{
		if (!timer)
		{
			return false;
		}

		using TimerInterval = std::chrono::duration<LONGLONG, std::ratio<1, 10000000>>;
		auto remaining = deadline - TickClock::now();
		if (remaining <= TickClock::duration::zero())
		{
			return true;
		}

		LARGE_INTEGER dueTime = {};
		dueTime.QuadPart = -(std::max)(1LL, std::chrono::duration_cast<TimerInterval>(remaining).count());
		if (!SetWaitableTimer(timer, &dueTime, 0, nullptr, nullptr, FALSE))
		{
			return false;
		}

		// Window messages must wake the loop even when the tick is not due.
		DWORD result = MsgWaitForMultipleObjectsEx(1, &timer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
		if (result == WAIT_OBJECT_0 + 1)
		{
			glfwPollEvents();
		}
		return result == WAIT_OBJECT_0 || result == WAIT_OBJECT_0 + 1;
	}
}

void RunGame(GLFWwindow* window)
{
	glfwSetFramebufferSizeCallback(window, FramebufferSize);
	glfwSetKeyCallback(window, KeyInput);
	glfwSetMouseButtonCallback(window, MouseInput);
	glfwSetCursorPosCallback(window, MouseMove);
	glfwSetScrollCallback(window, MouseScroll);
	glfwSetCursorEnterCallback(window, CursorEnter);
	glfwSetWindowFocusCallback(window, WindowFocus);
	if (glfwGetWindowAttrib(window, GLFW_HOVERED))
	{
		glfwGetCursorPos(window, &g_CursorX, &g_CursorY);
	}

	g_Monitor.Start();
	std::unique_ptr<void, decltype(&CloseHandle)> tickTimer(
		CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
			TIMER_MODIFY_STATE | SYNCHRONIZE), CloseHandle);
	const auto tickInterval = std::chrono::milliseconds(16);
	UpdateViewportAndPointer(window);
	RenderScene(window);
	g_LastTick = TickClock::now();
	auto nextTick = g_LastTick + tickInterval;
	while (!glfwWindowShouldClose(window))
	{
		if (TickClock::now() < nextTick)
		{
			if (!WaitForTickTimer(tickTimer.get(), nextTick))
			{
				tickTimer.reset();
				const auto remaining = nextTick - TickClock::now();
				if (remaining > TickClock::duration::zero())
				{
					// GLFW's Win32 timeout is truncated to whole milliseconds.
					const auto wait = std::chrono::duration_cast<std::chrono::milliseconds>(remaining)
						+ std::chrono::milliseconds(1);
					glfwWaitEventsTimeout(std::chrono::duration<double>(wait).count());
				}
			}
			continue;
		}

		glfwPollEvents();
		if (glfwWindowShouldClose(window))
		{
			break;
		}
		UpdateWeaponWheelHold(window);
		UpdateViewportAndPointer(window);
		const auto tickStart = TickClock::now();
		ProfileLog::Get().Cpu("frame.tick_late", ProfileLog::Milliseconds(nextTick, tickStart));
		// Schedule from the start of this tick so update time is part of the 16 ms interval.
		nextTick = tickStart + tickInterval;
		Tick(window, tickStart);
		if (g_FramebufferWidth > 0 && g_FramebufferHeight > 0 && !glfwGetWindowAttrib(window, GLFW_ICONIFIED))
		{
			RenderScene(window);
		}
	}
	g_Monitor.Stop();
}

int StartGame(GLFWwindow* window)
{
	glfwMakeContextCurrent(window);
	glewExperimental = GL_TRUE;
	if (glewInit() != GLEW_OK || !GLEW_VERSION_3_3)
	{
		std::cerr << "OpenGL 3.3 core support is required.\n";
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
		return 1;
	}

	glfwGetFramebufferSize(window, &g_FramebufferWidth, &g_FramebufferHeight);
	Renderer renderer(g_FramebufferWidth, g_FramebufferHeight);
	if (!renderer.IsInitialized())
	{
		std::cerr << "OpenGL 3.3 renderer initialization failed. See shader/resource errors above.\n";
		return 1;
	}

	g_Renderer = &renderer;
	RunGame(window);
	g_Renderer = nullptr;
	return 0;
}

void LogGlfwError(int code, const char* description)
{
	std::cerr << "GLFW error " << code << ": " << description << '\n';
}

void PlayGameSound(const wchar_t* sound)
{
	static const std::wstring directory = []()
	{
		wchar_t path[MAX_PATH] = {};
		GetModuleFileNameW(nullptr, path, MAX_PATH);
		std::wstring exe(path);
		return exe.substr(0, exe.find_last_of(L"\\/") + 1) + L"Audio/";
	}();
	PlaySoundW((directory + sound).c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

int main()
{
	g_Game.m_PlayShotSound = [](Weapon weapon)
	{
		PlayGameSound(weapon == Weapon::Shotgun ? L"Shotgun.wav" : weapon == Weapon::Smg ? L"Smg.wav" :
			weapon == Weapon::AssaultRifle ? L"Rifle.wav" : L"Pistol.wav");
	};
	g_Game.m_PlayScooterImpact = []() { PlayGameSound(L"ScooterImpact.wav"); };
	glfwSetErrorCallback(LogGlfwError);
	if (!glfwInit())
	{
		return 1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_ALPHA_BITS, 0);
	glfwWindowHint(GLFW_DEPTH_BITS, 24);
	glfwWindowHint(GLFW_STENCIL_BITS, 0);
	GLFWwindow* window = glfwCreateWindow(1280, 800, "신항 / 살아 있는 도시", nullptr, nullptr);
	int result = 1;
	if (window)
	{
		// StartGame destroys the renderer while this window's context is current.
		result = StartGame(window);
		glfwDestroyWindow(window);
	}
	glfwTerminate();
	return result;
}
