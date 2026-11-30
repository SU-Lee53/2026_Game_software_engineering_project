#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include "Renderer.h"
#include <cmath>
#include <iostream>
#include <limits>

void Renderer::LoadTextFont()
{
	wchar_t executable[MAX_PATH] = {};
	GetModuleFileNameW(nullptr, executable, MAX_PATH);
	std::wstring directory(executable);
	directory = directory.substr(0, directory.find_last_of(L"\\/") + 1);
	const std::wstring paths[] = {
		directory + L"Fonts/NotoSansKR-Regular.otf",
		L"Fonts/NotoSansKR-Regular.otf",
		L"SimpleGame/Fonts/NotoSansKR-Regular.otf"
	};
	for (const std::wstring& path : paths)
	{
		if (m_TextFont.Load(path.c_str()))
		{
			return;
		}
	}
	std::cerr << "Cannot load Fonts/NotoSansKR-Regular.otf.\n";
}

void Renderer::Text(float x, float y, const std::string& text, float r, float g, float b)
{
	Tint(r, g, b);
	DrawLabel(x, y, 0, text, float(m_WindowSizeX) - 36 - x);
}

void Renderer::DrawLabel(float x, float y, float z, const std::string& text)
{
	DrawLabel(x, y, z, text, std::numeric_limits<float>::infinity());
}

void Renderer::DrawLabel(float x, float y, float z, const std::string& text, float maxWidth, float glyphScale)
{
	if (text.empty() || maxWidth <= 0)
	{
		return;
	}
	auto sectionStart = std::chrono::steady_clock::now();
	Matrix transform = Multiply(m_Projection, m_Transform);
	float sx = transform[0] * x + transform[4] * y + transform[8] * z + transform[12];
	float sy = transform[1] * x + transform[5] * y + transform[9] * z + transform[13];
	float depth = transform[2] * x + transform[6] * y + transform[10] * z + transform[14];
	if (depth < -1 || depth > 1)
	{
		return;
	}
	float pixelX = 2.0f / m_WindowSizeX;
	float pixelY = 2.0f / m_WindowSizeY;
	sx = std::round((sx + 1) / pixelX) * pixelX - 1;
	sy = std::round((sy + 1) / pixelY) * pixelY - 1;
	m_TextFont.Layout(text, maxWidth / glyphScale, m_TextPlacements);
	pixelX *= glyphScale;
	pixelY *= glyphScale;
	if (m_TextPlacements.empty())
	{
		return;
	}

	GLuint shader = m_ActiveShader;
	GLuint texture = m_Texture;
	UseShader(m_SurfaceShader);
	m_Triangles.clear();
	for (const TextFont::Placement& placement : m_TextPlacements)
	{
		const TextFont::Glyph& glyph = *placement.m_Glyph;
		if (!glyph.m_Texture)
		{
			continue;
		}
		if (m_Texture != glyph.m_Texture)
		{
			SubmitVertices(m_Triangles, Identity(), true);
			m_Triangles.clear();
			m_Texture = glyph.m_Texture;
		}
		MeshVertex a = m_Vertex;
		a.x = sx + (std::round(placement.m_X) + glyph.m_Left) * pixelX;
		a.y = sy - (placement.m_Y + glyph.m_Top) * pixelY;
		a.z = depth;
		a.u = glyph.m_U0;
		a.v = glyph.m_V0;
		MeshVertex b = a;
		b.x += glyph.m_Width * pixelX;
		b.u = glyph.m_U1;
		MeshVertex c = b;
		c.y -= glyph.m_Height * pixelY;
		c.v = glyph.m_V1;
		MeshVertex d = c;
		d.x = a.x;
		d.u = a.u;
		m_Triangles.insert(m_Triangles.end(), { a, b, c, a, c, d });
	}
	m_FrameTimings.textBuildMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
	SubmitVertices(m_Triangles, Identity(), true);
	m_Texture = texture;
	UseShader(shader);
}
