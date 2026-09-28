#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include "Renderer.h"
#include "ProfileLog.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>

Renderer::Renderer(int windowSizeX, int windowSizeY)
{
	CreatePipeline();
	LoadModels();
	CreateMaterials();
	m_EnvironmentShader = LoadShader("Environment.vs", "Environment.fs");
	m_EnvironmentMvpUniform = m_EnvironmentShader ? glGetUniformLocation(m_EnvironmentShader, "u_Mvp") : -1;
	m_EnvironmentTimeUniform = m_EnvironmentShader ? glGetUniformLocation(m_EnvironmentShader, "u_Time") : -1;
	m_EnvironmentFireUniform = m_EnvironmentShader ? glGetUniformLocation(m_EnvironmentShader, "u_Fire") : -1;
	m_PostShader = LoadShader("PostProcess.vs", "PostProcess.fs");
	if (m_PostShader)
	{
		m_SceneUniform = glGetUniformLocation(m_PostShader, "u_Scene");
		m_TexelUniform = glGetUniformLocation(m_PostShader, "u_Texel");
		m_DamageUniform = glGetUniformLocation(m_PostShader, "u_Damage");
	}
	Resize(windowSizeX, windowSizeY);
	glGenQueries(GpuSectionCount * GpuQuerySlots, &m_GpuQueries[0][0]);
}

Renderer::~Renderer()
{
	// freeglut may have already destroyed the GL context when its main loop returns.
	if (wglGetCurrentContext())
	{
		glDeleteBuffers(1, &m_VertexBuffer);
		glDeleteVertexArrays(1, &m_VertexArray);
		glDeleteBuffers(1, &m_StaticVertexBuffer);
		glDeleteVertexArrays(1, &m_StaticVertexArray);
		glDeleteQueries(GpuSectionCount * GpuQuerySlots, &m_GpuQueries[0][0]);
		glDeleteTextures(1, &m_FontTexture);
		glDeleteProgram(m_SurfaceShader);
		glDeleteProgram(m_EnvironmentShader);
		ReleaseTarget();
		glDeleteTextures(MaterialCount, m_Materials);
		if (m_PostShader)
		{
			glDeleteProgram(m_PostShader);
		}
	}
}

bool Renderer::IsInitialized() const
{
	return m_Materials[0] != 0 && m_VertexArray != 0 && m_VertexBuffer != 0
		&& m_StaticVertexArray != 0 && m_StaticVertexBuffer != 0
		&& m_SurfaceShader != 0 && m_EnvironmentShader != 0 && m_PostShader != 0 && m_FontTexture != 0;
}

void Renderer::PollGpuTimers()
{
	ProfileLog::Scope profile("gpu.query_poll");
	const char* names[GpuSectionCount] = { "render.world", "render.post", "render.overlay" };
	for (int section = 0; section < GpuSectionCount; ++section)
	{
		for (int slot = 0; slot < GpuQuerySlots; ++slot)
		{
			if (!m_GpuPending[section][slot])
			{
				continue;
			}
			GLint available = GL_FALSE;
			glGetQueryObjectiv(m_GpuQueries[section][slot], GL_QUERY_RESULT_AVAILABLE, &available);
			if (available)
			{
				GLuint64 nanoseconds = 0;
				glGetQueryObjectui64v(m_GpuQueries[section][slot], GL_QUERY_RESULT, &nanoseconds);
				ProfileLog::Get().Gpu(names[section], static_cast<double>(nanoseconds) / 1000000.0);
				m_GpuPending[section][slot] = false;
			}
		}
	}
}

bool Renderer::BeginGpuTimer(GpuSection section)
{
	int slot = m_GpuFrame % GpuQuerySlots;
	if (!m_GpuQueries[section][slot] || m_GpuPending[section][slot])
	{
		ProfileLog::Get().Count("gpu.query_skipped");
		return false;
	}
	glBeginQuery(GL_TIME_ELAPSED, m_GpuQueries[section][slot]);
	return true;
}

void Renderer::EndGpuTimer(GpuSection section)
{
	glEndQuery(GL_TIME_ELAPSED);
	m_GpuPending[section][m_GpuFrame % GpuQuerySlots] = true;
}

void Renderer::CreateMaterials()
{
	glGenTextures(MaterialCount, m_Materials);
	for (int material = 0; material < MaterialCount; ++material)
	{
		std::vector<unsigned char> pixels(128 * 128 * 3);
		for (int y = 0; y < 128; ++y)
		{
			for (int x = 0; x < 128; ++x)
			{
				unsigned int hash = (x * 73856093u) ^ (y * 19349663u) ^ (material * 83492791u);
				hash ^= hash >> 13;
				float noise = float(hash % 256) / 255.0f;
				float value = 0.8f + noise * 0.2f;
				if (material == Grass)
				{
					value = 0.67f + noise * 0.25f + 0.07f * std::sin(x * 0.3f) * std::cos(y * 0.2f);
				}
				else if (material == Asphalt)
				{
					value = 0.62f + noise * 0.26f;
					if ((x + y * 3) % 97 == 0)
					{
						value *= 0.65f;
					}
				}
				else if (material == Brick)
				{
					bool mortar = y % 16 < 2 || (x + (y / 16 % 2) * 16) % 32 < 2;
					value = mortar ? 0.43f : 0.76f + noise * 0.23f;
				}
				else if (material == Roof)
				{
					value *= x % 8 < 2 ? 0.65f : 1.0f;
				}
				else if (material == Wood)
				{
					value = 0.65f + 0.12f * std::sin(x * 0.5f + std::sin(y * 0.08f)) + noise * 0.12f;
				}
				else if (material == Water)
				{
					value = 0.84f + std::sin(x * 0.19635f + std::sin(y * 0.098175f)) * 0.09f + noise * 0.06f;
				}
				unsigned char shade = static_cast<unsigned char>((std::min)(255.0f, value * 255));
				int index = (y * 128 + x) * 3;
				pixels[index] = shade;
				pixels[index + 1] = shade;
				pixels[index + 2] = shade;
			}
		}
		glBindTexture(GL_TEXTURE_2D, m_Materials[material]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, 128, 128, 0, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
		glGenerateMipmap(GL_TEXTURE_2D);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	}
	glBindTexture(GL_TEXTURE_2D, 0);
}

GLuint Renderer::LoadShader(const char* vertex, const char* fragment)
{
	const char* files[] = { vertex, fragment };
	GLuint shaders[2] = {};
	for (int i = 0; i < 2; ++i)
	{
		std::string source;
		wchar_t executable[MAX_PATH] = {};
		GetModuleFileNameW(nullptr, executable, MAX_PATH);
		std::wstring directory(executable);
		directory = directory.substr(0, directory.find_last_of(L"\\/") + 1);
		std::wstring name(files[i], files[i] + std::char_traits<char>::length(files[i]));
		const std::wstring paths[] = { directory + L"Shaders/" + name, L"Shaders/" + name, L"SimpleGame/Shaders/" + name };
		for (const std::wstring& path : paths)
		{
			std::ifstream file(path.c_str(), std::ios::binary);
			if (file)
			{
				source.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
				break;
			}
		}
		if (source.size() >= 3 && static_cast<unsigned char>(source[0]) == 0xef)
		{
			source.erase(0, 3);
		}
		shaders[i] = glCreateShader(i == 0 ? GL_VERTEX_SHADER : GL_FRAGMENT_SHADER);
		const char* text = source.c_str();
		glShaderSource(shaders[i], 1, &text, nullptr);
		glCompileShader(shaders[i]);
		GLint success = 0;
		glGetShaderiv(shaders[i], GL_COMPILE_STATUS, &success);
		if (!success)
		{
			char log[2048] = {};
			glGetShaderInfoLog(shaders[i], sizeof(log), nullptr, log);
			std::cerr << files[i] << ": " << log << "\nShader program creation failed.\n";
			glDeleteShader(shaders[0]);
			if (i == 1)
			{
				glDeleteShader(shaders[1]);
			}
			return 0;
		}
	}
	GLuint program = glCreateProgram();
	glAttachShader(program, shaders[0]);
	glAttachShader(program, shaders[1]);
	glLinkProgram(program);
	glDeleteShader(shaders[0]);
	glDeleteShader(shaders[1]);
	GLint linked = 0;
	glGetProgramiv(program, GL_LINK_STATUS, &linked);
	if (!linked)
	{
		char log[2048] = {};
		glGetProgramInfoLog(program, sizeof(log), nullptr, log);
		std::cerr << "Shader link failed: " << log << '\n';
		glDeleteProgram(program);
		return 0;
	}
	return program;
}

void Renderer::ReleaseTarget()
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDeleteFramebuffers(1, &m_Framebuffer);
	glDeleteTextures(1, &m_SceneTexture);
	glDeleteRenderbuffers(1, &m_DepthBuffer);
	m_Framebuffer = m_SceneTexture = m_DepthBuffer = 0;
	m_PostReady = false;
}

void Renderer::Resize(int width, int height)
{
	m_WindowSizeX = (std::max)(width, 1);
	m_WindowSizeY = (std::max)(height, 1);
	m_Scale = (std::max)(4.0f, m_WindowSizeY / 82.0f);
	m_BuiltGame = nullptr;
	glViewport(0, 0, m_WindowSizeX, m_WindowSizeY);
	ReleaseTarget();
	if (!m_PostShader)
	{
		return;
	}
	glGenTextures(1, &m_SceneTexture);
	glBindTexture(GL_TEXTURE_2D, m_SceneTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_WindowSizeX, m_WindowSizeY, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glGenRenderbuffers(1, &m_DepthBuffer);
	glBindRenderbuffer(GL_RENDERBUFFER, m_DepthBuffer);
	glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, m_WindowSizeX, m_WindowSizeY);
	glGenFramebuffers(1, &m_Framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, m_Framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_SceneTexture, 0);
	glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_DepthBuffer);
	m_PostReady = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	if (!m_PostReady)
	{
		std::cerr << "Scene framebuffer unavailable; rendering without post processing.\n";
		ReleaseTarget();
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glBindTexture(GL_TEXTURE_2D, 0);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);
	m_BoundTexture = 0;
}

void Renderer::PostProcess(float damage)
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	UseShader(m_PostShader);
	m_Texture = m_SceneTexture;
	glUniform1i(m_SceneUniform, 0);
	glUniform2f(m_TexelUniform, 1.0f / m_WindowSizeX, 1.0f / m_WindowSizeY);
	glUniform1f(m_DamageUniform, (std::min)(1.0f, damage / 0.3f));
	BeginMesh(Primitive::Quads);
	Uv(0, 0);
	Vertex(-1, -1);
	Uv(1, 0);
	Vertex(1, -1);
	Uv(1, 1);
	Vertex(1, 1);
	Uv(0, 1);
	Vertex(-1, 1);
	SubmitMesh();
	UseShader(0);
	UseMaterial(-1);
	glEnable(GL_BLEND);
}

void Renderer::LoadModels()
{
	// Versioned, fixed-size primitive mesh cache, stored beside the executable.
	// Boxes, actors, props, circles and ellipses share these normalized vertices.
	wchar_t executable[MAX_PATH] = {};
	GetModuleFileNameW(nullptr, executable, MAX_PATH);
	std::wstring directory(executable);
	directory = directory.substr(0, directory.find_last_of(L"\\/") + 1) + L"Cache";
	CreateDirectoryW(directory.c_str(), nullptr);
	std::wstring path = directory + L"/primitives-v1.bin";
	const unsigned int signature = 0x53474d31;
	const unsigned int count = 159;
	m_ModelVertices.resize(count);
	unsigned int header = 0;
	unsigned int storedHash = 0;
	std::ifstream input(path.c_str(), std::ios::binary);
	input.read(reinterpret_cast<char*>(&header), sizeof(header));
	input.read(reinterpret_cast<char*>(&storedHash), sizeof(storedHash));
	input.read(reinterpret_cast<char*>(m_ModelVertices.data()), count * sizeof(float));
	auto checksum = [&]()
	{
		unsigned int hash = 2166136261u;
		const unsigned char* bytes = reinterpret_cast<const unsigned char*>(m_ModelVertices.data());
		for (size_t i = 0; i < count * sizeof(float); ++i)
		{
			hash = (hash ^ bytes[i]) * 16777619u;
		}
		return hash;
	};
	bool valid = input && header == signature && storedHash == checksum();
	for (float value : m_ModelVertices)
	{
		valid = valid && std::isfinite(value) && std::abs(value) <= 1.001f;
	}
	if (valid)
	{
		std::cerr << "Primitive models loaded from cache.\n";
		return;
	}
	input.close();
	const float box[] = {
		-0.5f,-0.5f,0, 0.5f,-0.5f,0, 0.5f,-0.5f,1, -0.5f,-0.5f,1,
		0.5f,0.5f,0, -0.5f,0.5f,0, -0.5f,0.5f,1, 0.5f,0.5f,1,
		-0.5f,0.5f,0, -0.5f,-0.5f,0, -0.5f,-0.5f,1, -0.5f,0.5f,1,
		0.5f,-0.5f,0, 0.5f,0.5f,0, 0.5f,0.5f,1, 0.5f,-0.5f,1,
		-0.5f,-0.5f,1, 0.5f,-0.5f,1, 0.5f,0.5f,1, -0.5f,0.5f,1
	};
	std::copy(box, box + 60, m_ModelVertices.begin());
	for (int i = 0; i <= 32; ++i)
	{
		m_ModelVertices[60 + i * 3] = std::cos(i * 3.14159265f / 16);
		m_ModelVertices[61 + i * 3] = std::sin(i * 3.14159265f / 16);
		m_ModelVertices[62 + i * 3] = 0;
	}
	storedHash = checksum();
	std::ofstream output(path.c_str(), std::ios::binary | std::ios::trunc);
	output.write(reinterpret_cast<const char*>(&signature), sizeof(signature));
	output.write(reinterpret_cast<const char*>(&storedHash), sizeof(storedHash));
	output.write(reinterpret_cast<const char*>(m_ModelVertices.data()), count * sizeof(float));
	if (!output)
	{
		std::cerr << "Cannot write model cache; using generated models in memory.\n";
	}
}
