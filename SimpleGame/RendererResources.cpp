#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "Renderer.h"
#include "ProfileLog.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace
{
	GLuint LoadWeaponIconTexture()
	{
		using Microsoft::WRL::ComPtr;
		wchar_t executable[MAX_PATH] = {};
		DWORD length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
		if (length == 0 || length >= MAX_PATH)
		{
			return 0;
		}
		std::wstring path(executable, length);
		path.resize(path.find_last_of(L"\\/") + 1);
		path += L"UI/WeaponIcons.png";

		ComPtr<IWICImagingFactory> factory;
		ComPtr<IWICBitmapDecoder> decoder;
		ComPtr<IWICBitmapFrameDecode> frame;
		ComPtr<IWICFormatConverter> converter;
		UINT width = 0;
		UINT height = 0;
		if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(factory.GetAddressOf()))) ||
			FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, decoder.GetAddressOf())) ||
			FAILED(decoder->GetFrame(0, frame.GetAddressOf())) ||
			FAILED(frame->GetSize(&width, &height)) || width == 0 || height == 0 || width > 4096 || height > 4096 ||
			FAILED(factory->CreateFormatConverter(converter.GetAddressOf())) ||
			FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)))
		{
			return 0;
		}
		const UINT stride = width * 4;
		std::vector<unsigned char> pixels(stride * height);
		if (FAILED(converter->CopyPixels(nullptr, stride, stride * height, pixels.data())))
		{
			return 0;
		}
		GLuint texture = 0;
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		// The atlas supplies silhouettes. The HUD chooses their color.
		const GLint swizzle[] = { GL_ONE, GL_ONE, GL_ONE, GL_ALPHA };
		glTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_RGBA, swizzle);
		glGenerateMipmap(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, 0);
		return texture;
	}
}

void Renderer::LoadWeaponIcons()
{
	const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	if (SUCCEEDED(com) || com == RPC_E_CHANGED_MODE)
	{
		m_WeaponIcons = LoadWeaponIconTexture();
	}
	if (SUCCEEDED(com))
	{
		CoUninitialize();
	}
	if (!m_WeaponIcons)
	{
		std::cerr << "Cannot load UI/WeaponIcons.png. The weapon wheel will use text labels.\n";
	}
}

Renderer::Renderer(int windowSizeX, int windowSizeY)
{
	CreatePipeline();
	LoadWeaponIcons();
	LoadTextFont();
	CreateEffectGeometry();
	CreateResourcePipeline();
	CreateMaterials();
	m_EnvironmentShader = LoadShader("Environment.vs", "Environment.fs");
	m_EnvironmentMvpUniform = m_EnvironmentShader ? glGetUniformLocation(m_EnvironmentShader, "u_Mvp") : -1;
	m_EnvironmentTimeUniform = m_EnvironmentShader ? glGetUniformLocation(m_EnvironmentShader, "u_Time") : -1;
	m_EnvironmentEffectUniform = m_EnvironmentShader ? glGetUniformLocation(m_EnvironmentShader, "u_Effect") : -1;
	m_WaterBoundsUniform = m_EnvironmentShader ? glGetUniformLocation(m_EnvironmentShader, "u_WaterBounds") : -1;
	m_PostShader = LoadShader("PostProcess.vs", "PostProcess.fs");
	if (m_PostShader)
	{
		m_SceneUniform = glGetUniformLocation(m_PostShader, "u_Scene");
		m_TexelUniform = glGetUniformLocation(m_PostShader, "u_Texel");
		m_DamageUniform = glGetUniformLocation(m_PostShader, "u_Damage");
		m_SolarTimeUniform = glGetUniformLocation(m_PostShader, "u_SolarTime");
		m_WorldToClipUniform = glGetUniformLocation(m_PostShader, "u_WorldToClip");
		m_CloudTimeUniform = glGetUniformLocation(m_PostShader, "u_CloudTime");
		UseShader(m_PostShader);
		glUniform1i(glGetUniformLocation(m_PostShader, "u_Depth"), 2);
		UseShader(0);
	}
	Resize(windowSizeX, windowSizeY);
	glGenQueries(GpuSectionCount * GpuQuerySlots, &m_GpuQueries[0][0]);
}

Renderer::~Renderer()
{
	ReleaseResourcePipeline();
	glDeleteBuffers(1, &m_VertexBuffer);
	glDeleteVertexArrays(1, &m_VertexArray);
	glDeleteBuffers(1, &m_StaticVertexBuffer);
	glDeleteVertexArrays(1, &m_StaticVertexArray);
	glDeleteQueries(GpuSectionCount * GpuQuerySlots, &m_GpuQueries[0][0]);
	glDeleteProgram(m_SurfaceShader);
	glDeleteProgram(m_EnvironmentShader);
	ReleaseTarget();
	glDeleteTextures(1, &m_WeaponIcons);
	glDeleteTextures(MaterialCount, m_Materials);
	if (m_PostShader)
	{
		glDeleteProgram(m_PostShader);
	}
}

bool Renderer::IsInitialized() const
{
	return m_ResourceShader != 0 && m_ResourceVertexArray != 0 && m_ResourceVertexBuffer != 0 && m_ResourceIndexBuffer != 0
		&& m_ResourceTexture != 0 && m_GroundTile.size() == 6 && m_Materials[0] != 0 && m_VertexArray != 0 && m_VertexBuffer != 0
		&& m_StaticVertexArray != 0 && m_StaticVertexBuffer != 0
		&& m_SurfaceShader != 0 && m_EnvironmentShader != 0 && m_PostShader != 0 && m_TextFont.IsLoaded();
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
	if (m_Resources.m_Pixels.empty())
	{
		return;
	}
	const char* names[] = { "grass_BaseColor", "asphalt_BaseColor", "concrete_BaseColor", "brick_BaseColor",
		"rust_BaseColor", "water_BaseColor", "wood_BaseColor" };
	for (const char* name : names)
	{
		if (std::find(m_Resources.m_TextureNames.begin(), m_Resources.m_TextureNames.end(), name) == m_Resources.m_TextureNames.end())
		{
			std::cerr << "Required Resource texture missing: " << name << '\n';
			return;
		}
	}
	glGenTextures(MaterialCount, m_Materials);
	for (int material = 0; material < MaterialCount; ++material)
	{
		auto found = std::find(m_Resources.m_TextureNames.begin(), m_Resources.m_TextureNames.end(), names[material]);
		size_t layer = static_cast<size_t>(found - m_Resources.m_TextureNames.begin());
		size_t bytes = size_t(m_Resources.m_TextureSize) * m_Resources.m_TextureSize * 4;
		// Terrain colors were authored for neutral procedural textures. Preserve
		// their average brightness when applying the pack's colored surfaces.
		for (int channel = 0; channel < 3; ++channel)
		{
			double total = 0;
			for (size_t pixel = 0; pixel < bytes; pixel += 4)
			{
				total += m_Resources.m_Pixels[layer * bytes + pixel + channel];
			}
			float average = static_cast<float>(total / (bytes / 4) / 255);
			m_MaterialScale[material][channel] = 1 / (std::max)(0.05f, average);
		}
		glBindTexture(GL_TEXTURE_2D, m_Materials[material]);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_Resources.m_TextureSize, m_Resources.m_TextureSize,
			0, GL_RGBA, GL_UNSIGNED_BYTE, m_Resources.m_Pixels.data() + layer * bytes);
		glGenerateMipmap(GL_TEXTURE_2D);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	}
	std::vector<unsigned char>().swap(m_Resources.m_Pixels);
	glBindTexture(GL_TEXTURE_2D, 0);
	m_BoundTexture = 0;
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

void Renderer::CreateMultisampleTarget()
{
	constexpr GLsizei samples = 4;
	GLint maxSamples = 0;
	glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
	if (maxSamples < samples)
	{
		return;
	}
	glGenFramebuffers(1, &m_MultisampleFramebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, m_MultisampleFramebuffer);
	auto attach = [&](GLuint& buffer, GLenum format, GLenum attachment)
	{
		glGenRenderbuffers(1, &buffer);
		glBindRenderbuffer(GL_RENDERBUFFER, buffer);
		glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, format, m_WindowSizeX, m_WindowSizeY);
		glFramebufferRenderbuffer(GL_FRAMEBUFFER, attachment, GL_RENDERBUFFER, buffer);
	};
	attach(m_MultisampleColor, GL_RGBA8, GL_COLOR_ATTACHMENT0);
	attach(m_MultisampleDepth, GL_DEPTH_COMPONENT24, GL_DEPTH_ATTACHMENT);
	glBindRenderbuffer(GL_RENDERBUFFER, 0);
	if (!m_MultisampleFramebuffer || !m_MultisampleColor || !m_MultisampleDepth ||
		glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
	{
		std::cerr << "4x MSAA unavailable; using the single-sample scene.\n";
		ReleaseMultisampleTarget();
		return;
	}
	glEnable(GL_MULTISAMPLE);
}

void Renderer::ReleaseMultisampleTarget()
{
	glDeleteFramebuffers(1, &m_MultisampleFramebuffer);
	glDeleteRenderbuffers(1, &m_MultisampleColor);
	glDeleteRenderbuffers(1, &m_MultisampleDepth);
	m_MultisampleFramebuffer = m_MultisampleColor = m_MultisampleDepth = 0;
}

void Renderer::ReleaseTarget()
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	ReleaseMultisampleTarget();
	glDeleteFramebuffers(1, &m_Framebuffer);
	glDeleteTextures(1, &m_SceneTexture);
	glDeleteTextures(1, &m_DepthTexture);
	m_Framebuffer = m_SceneTexture = m_DepthTexture = 0;
	m_PostReady = false;
}

void Renderer::Resize(int width, int height)
{
	m_WindowSizeX = (std::max)(width, 1);
	m_WindowSizeY = (std::max)(height, 1);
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
	glGenTextures(1, &m_DepthTexture);
	glBindTexture(GL_TEXTURE_2D, m_DepthTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, m_WindowSizeX, m_WindowSizeY, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glGenFramebuffers(1, &m_Framebuffer);
	glBindFramebuffer(GL_FRAMEBUFFER, m_Framebuffer);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_SceneTexture, 0);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_DepthTexture, 0);
	m_PostReady = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
	if (!m_PostReady)
	{
		std::cerr << "Scene framebuffer unavailable; rendering without post processing.\n";
		ReleaseTarget();
	}
	else
	{
		CreateMultisampleTarget();
		UseShader(m_PostShader);
		glUniform1i(glGetUniformLocation(m_PostShader, "u_FilterEdges"), m_MultisampleFramebuffer == 0);
		UseShader(0);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glBindTexture(GL_TEXTURE_2D, 0);
	m_BoundTexture = 0;
}

void Renderer::PostProcess(float damage, int minutesOfDay)
{
	if (m_MultisampleFramebuffer)
	{
		glBindFramebuffer(GL_READ_FRAMEBUFFER, m_MultisampleFramebuffer);
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_Framebuffer);
		glBlitFramebuffer(0, 0, m_WindowSizeX, m_WindowSizeY, 0, 0, m_WindowSizeX, m_WindowSizeY,
			GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT, GL_NEAREST);
	}
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	UseShader(m_PostShader);
	const Matrix worldToClip = Multiply(m_Projection, m_Transform);
	glUniformMatrix4fv(m_WorldToClipUniform, 1, GL_FALSE, worldToClip.data());
	glUniform1f(m_CloudTimeUniform, m_ResourceTime);
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, m_DepthTexture);
	glActiveTexture(GL_TEXTURE0);
	m_Texture = m_SceneTexture;
	glUniform1i(m_SceneUniform, 0);
	glUniform2f(m_SolarTimeUniform, minutesOfDay / 60.0f, m_Daylight);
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
	glActiveTexture(GL_TEXTURE2);
	glBindTexture(GL_TEXTURE_2D, 0);
	glActiveTexture(GL_TEXTURE0);
	UseShader(0);
	UseMaterial(-1);
	glEnable(GL_BLEND);
}

void Renderer::CreateEffectGeometry()
{
	// Only transient overlay/effect geometry uses these mathematical helpers.
	// Every physical world object is supplied by Resource/Runtime/game-assets.sgr.
	m_CircleVertices.assign(66, 0);
	for (int i = 0; i <= 32; ++i)
	{
		m_CircleVertices[i * 2] = std::cos(i * 3.14159265f / 16);
		m_CircleVertices[i * 2 + 1] = std::sin(i * 3.14159265f / 16);
	}
}
