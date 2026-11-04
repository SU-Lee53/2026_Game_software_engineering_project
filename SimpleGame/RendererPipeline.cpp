#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include "Renderer.h"
#include "ProfileLog.h"
#include <cmath>
#include <cstddef>
#include <iostream>

namespace
{
	constexpr int FontFirstGlyph = 32;
	constexpr int FontLastGlyph = 126;
	constexpr int FontColumns = 16;
	constexpr int FontCellSize = 16;
	constexpr int FontAdvance = 8;
	constexpr int FontAtlasWidth = FontColumns * FontCellSize;
	constexpr int FontAtlasHeight = (FontLastGlyph / FontColumns + 1) * FontCellSize;
}

Renderer::Matrix Renderer::Identity()
{
	return { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
}

Renderer::Matrix Renderer::Multiply(const Matrix& left, const Matrix& right)
{
	Matrix result = {};
	for (int column = 0; column < 4; ++column)
	{
		for (int row = 0; row < 4; ++row)
		{
			for (int k = 0; k < 4; ++k)
			{
				result[column * 4 + row] += left[k * 4 + row] * right[column * 4 + k];
			}
		}
	}
	return result;
}

void Renderer::ResetTransform()
{
	m_Transform = Identity();
}

void Renderer::PushTransform()
{
	m_TransformStack.push_back(m_Transform);
}

void Renderer::PopTransform()
{
	m_Transform = m_TransformStack.back();
	m_TransformStack.pop_back();
}

void Renderer::Translate(float x, float y, float z)
{
	Matrix translation = Identity();
	translation[12] = x;
	translation[13] = y;
	translation[14] = z;
	m_Transform = Multiply(m_Transform, translation);
}

void Renderer::Rotate(float degrees, float x, float y, float z)
{
	float length = std::sqrt(x * x + y * y + z * z);
	if (length == 0)
	{
		return;
	}
	x /= length;
	y /= length;
	z /= length;
	float c = std::cos(degrees * 0.01745329252f);
	float s = std::sin(degrees * 0.01745329252f);
	float t = 1 - c;
	Matrix rotation = {
		t * x * x + c, t * x * y + s * z, t * x * z - s * y, 0,
		t * x * y - s * z, t * y * y + c, t * y * z + s * x, 0,
		t * x * z + s * y, t * y * z - s * x, t * z * z + c, 0,
		0, 0, 0, 1
	};
	m_Transform = Multiply(m_Transform, rotation);
}

void Renderer::SetProjection(float left, float right, float bottom, float top, float nearPlane, float farPlane)
{
	m_Projection = Identity();
	m_Projection[0] = 2 / (right - left);
	m_Projection[5] = 2 / (top - bottom);
	m_Projection[10] = -2 / (farPlane - nearPlane);
	m_Projection[12] = -(right + left) / (right - left);
	m_Projection[13] = -(top + bottom) / (top - bottom);
	m_Projection[14] = -(farPlane + nearPlane) / (farPlane - nearPlane);
}

void Renderer::CreatePipeline()
{
	m_SurfaceShader = LoadShader("SolidRect.vs", "SolidRect.fs");
	if (!m_SurfaceShader)
	{
		return;
	}
	m_SurfaceMvpUniform = glGetUniformLocation(m_SurfaceShader, "u_Mvp");
	m_TextureUniform = glGetUniformLocation(m_SurfaceShader, "u_Texture");
	m_TexturedUniform = glGetUniformLocation(m_SurfaceShader, "u_Textured");
	m_FontUniform = glGetUniformLocation(m_SurfaceShader, "u_Font");
	glGenVertexArrays(1, &m_VertexArray);
	glGenBuffers(1, &m_VertexBuffer);
	glBindVertexArray(m_VertexArray);
	glBindBuffer(GL_ARRAY_BUFFER, m_VertexBuffer);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), reinterpret_cast<void*>(offsetof(MeshVertex, x)));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), reinterpret_cast<void*>(offsetof(MeshVertex, u)));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), reinterpret_cast<void*>(offsetof(MeshVertex, r)));
	glGenVertexArrays(1, &m_StaticVertexArray);
	glGenBuffers(1, &m_StaticVertexBuffer);
	glBindVertexArray(m_StaticVertexArray);
	glBindBuffer(GL_ARRAY_BUFFER, m_StaticVertexBuffer);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), reinterpret_cast<void*>(offsetof(MeshVertex, x)));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), reinterpret_cast<void*>(offsetof(MeshVertex, u)));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(MeshVertex), reinterpret_cast<void*>(offsetof(MeshVertex, r)));
	glBindVertexArray(0);
	glBindBuffer(GL_ARRAY_BUFFER, 0);
	m_Mesh.reserve(128);
	m_Triangles.reserve(256);
	CreateFontAtlas();
}

void Renderer::CreateFontAtlas()
{
	// GDI rasterizes the HUD font once. Drawing uses the OpenGL core texture pipeline.
	HDC dc = CreateCompatibleDC(nullptr);
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	info.bmiHeader.biWidth = FontAtlasWidth;
	info.bmiHeader.biHeight = -FontAtlasHeight;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;
	void* pixels = nullptr;
	HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
	HFONT font = CreateFontW(-13, FontAdvance, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, ANSI_CHARSET,
		OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
	if (!dc || !bitmap || !font || !pixels)
	{
		std::cerr << "Cannot create the font atlas.\n";
		if (font)
		{
			DeleteObject(font);
		}
		if (bitmap)
		{
			DeleteObject(bitmap);
		}
		if (dc)
		{
			DeleteDC(dc);
		}
		return;
	}
	HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
	HGDIOBJ oldFont = SelectObject(dc, font);
	PatBlt(dc, 0, 0, FontAtlasWidth, FontAtlasHeight, BLACKNESS);
	SetBkMode(dc, TRANSPARENT);
	SetTextColor(dc, RGB(255, 255, 255));
	TEXTMETRICW metrics = {};
	GetTextMetricsW(dc, &metrics);
	m_FontAscent = metrics.tmAscent;
	for (int code = FontFirstGlyph; code <= FontLastGlyph; ++code)
	{
		wchar_t character = static_cast<wchar_t>(code);
		TextOutW(dc, code % FontColumns * FontCellSize, code / FontColumns * FontCellSize, &character, 1);
	}
	GdiFlush();
	std::vector<unsigned char> coverage(FontAtlasWidth * FontAtlasHeight);
	const unsigned char* source = static_cast<unsigned char*>(pixels);
	for (int i = 0; i < FontAtlasWidth * FontAtlasHeight; ++i)
	{
		coverage[i] = source[i * 4];
	}
	SelectObject(dc, oldFont);
	SelectObject(dc, oldBitmap);
	DeleteObject(font);
	DeleteObject(bitmap);
	DeleteDC(dc);
	glGenTextures(1, &m_FontTexture);
	glBindTexture(GL_TEXTURE_2D, m_FontTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, FontAtlasWidth, FontAtlasHeight, 0, GL_RED, GL_UNSIGNED_BYTE, coverage.data());
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::UseShader(GLuint program)
{
	GLuint desired = program ? program : m_SurfaceShader;
	if (m_ActiveShader != desired)
	{
		m_ActiveShader = desired;
		glUseProgram(desired);
		ProfileLog::Get().Count("render.shader_switches");
	}
}

void Renderer::BindCurrentTexture()
{
	if (m_BoundTexture != m_Texture)
	{
		glBindTexture(GL_TEXTURE_2D, m_Texture);
		m_BoundTexture = m_Texture;
		ProfileLog::Get().Count("render.texture_binds");
	}
}

void Renderer::BindVertexStream(GLuint vertexArray, GLuint vertexBuffer)
{
	if (m_BoundVertexArray != vertexArray)
	{
		glBindVertexArray(vertexArray);
		m_BoundVertexArray = vertexArray;
	}
	if (m_BoundArrayBuffer != vertexBuffer)
	{
		glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
		m_BoundArrayBuffer = vertexBuffer;
	}
}

void Renderer::BeginMesh(Primitive primitive)
{
	m_Primitive = primitive;
	m_Mesh.clear();
}

void Renderer::Vertex(float x, float y, float z)
{
	m_Vertex.x = x;
	m_Vertex.y = y;
	m_Vertex.z = z;
	m_Mesh.push_back(m_Vertex);
}

void Renderer::Uv(float u, float v)
{
	m_Vertex.u = u;
	m_Vertex.v = v;
}

void Renderer::Tint(float r, float g, float b, float a)
{
	m_Vertex.r = r;
	m_Vertex.g = g;
	m_Vertex.b = b;
	m_Vertex.a = a;
}

void Renderer::SubmitVertices(const std::vector<MeshVertex>& vertices, const Matrix& transform, bool text)
{
	if (vertices.empty())
	{
		return;
	}
	auto sectionStart = std::chrono::steady_clock::now();
	if (m_ActiveShader == m_SurfaceShader)
	{
		glUniformMatrix4fv(m_SurfaceMvpUniform, 1, GL_FALSE, transform.data());
		glUniform1i(m_TextureUniform, 0);
		glUniform1i(m_TexturedUniform, m_Texture != 0);
		glUniform1i(m_FontUniform, text);
	}
	else if (m_ActiveShader == m_EnvironmentShader)
	{
		glUniformMatrix4fv(m_EnvironmentMvpUniform, 1, GL_FALSE, transform.data());
	}
	BindCurrentTexture();
	BindVertexStream(m_VertexArray, m_VertexBuffer);
	// Orphan once per frame, then append meshes without replacing in-flight data.
	size_t bytes = vertices.size() * sizeof(MeshVertex);
	if (m_StreamUsedBytes == 0 || m_StreamUsedBytes + bytes > m_StreamCapacityBytes)
	{
		if (m_StreamCapacityBytes == 0)
		{
			m_StreamCapacityBytes = 4 * 1024 * 1024;
		}
		while (bytes > m_StreamCapacityBytes)
		{
			m_StreamCapacityBytes *= 2;
		}
		glBufferData(GL_ARRAY_BUFFER, m_StreamCapacityBytes, nullptr, GL_STREAM_DRAW);
		m_StreamUsedBytes = 0;
		ProfileLog::Get().Count("render.stream_orphans");
	}
	glBufferSubData(GL_ARRAY_BUFFER, m_StreamUsedBytes, bytes, vertices.data());
	glDrawArrays(GL_TRIANGLES, static_cast<GLint>(m_StreamUsedBytes / sizeof(MeshVertex)), static_cast<GLsizei>(vertices.size()));
	m_StreamUsedBytes += bytes;
	ProfileLog::Get().Count("render.stream_upload_bytes", bytes);
	ProfileLog::Get().Count("render.vertices", vertices.size());
	if (text)
	{
		++m_TextDrawCalls;
	}
	else
	{
		++m_DrawCalls;
	}
	m_FrameTimings.streamSubmitMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
}

void Renderer::SubmitMesh()
{
	auto sectionStart = std::chrono::steady_clock::now();
	m_Triangles.clear();
	Matrix transform = Multiply(m_Projection, m_Transform);
	auto triangle = [&](size_t a, size_t b, size_t c)
	{
		m_Triangles.push_back(m_Mesh[a]);
		m_Triangles.push_back(m_Mesh[b]);
		m_Triangles.push_back(m_Mesh[c]);
	};
	if (m_Primitive == Primitive::Quads)
	{
		for (size_t i = 0; i + 3 < m_Mesh.size(); i += 4)
		{
			triangle(i, i + 1, i + 2);
			triangle(i, i + 2, i + 3);
		}
	}
	else if (m_Primitive == Primitive::Fan)
	{
		for (size_t i = 1; i + 1 < m_Mesh.size(); ++i)
		{
			triangle(0, i, i + 1);
		}
	}
	else if (m_Primitive == Primitive::Strip)
	{
		for (size_t i = 0; i + 2 < m_Mesh.size(); ++i)
		{
			triangle(i + (i % 2), i + 1 - (i % 2), i + 2);
		}
	}
	else
	{
		// Screen-width strokes avoid the driver-dependent wide-line core limits.
		// This renderer uses orthographic projections, so clip w is always one.
		for (MeshVertex& vertex : m_Mesh)
		{
			float x = vertex.x;
			float y = vertex.y;
			float z = vertex.z;
			vertex.x = transform[0] * x + transform[4] * y + transform[8] * z + transform[12];
			vertex.y = transform[1] * x + transform[5] * y + transform[9] * z + transform[13];
			vertex.z = transform[2] * x + transform[6] * y + transform[10] * z + transform[14];
		}
		auto quad = [&](MeshVertex a, MeshVertex b, MeshVertex c, MeshVertex d)
		{
			m_Triangles.insert(m_Triangles.end(), { a, b, c, a, c, d });
		};
		if (m_Primitive == Primitive::Lines)
		{
			for (size_t i = 0; i + 1 < m_Mesh.size(); i += 2)
			{
				MeshVertex a = m_Mesh[i];
				MeshVertex b = m_Mesh[i + 1];
				float dx = (b.x - a.x) * m_WindowSizeX;
				float dy = (b.y - a.y) * m_WindowSizeY;
				float length = std::sqrt(dx * dx + dy * dy);
				if (length < 0.0001f)
				{
					continue;
				}
				float ox = -dy / length * m_StrokeWidth / m_WindowSizeX;
				float oy = dx / length * m_StrokeWidth / m_WindowSizeY;
				MeshVertex c = b;
				MeshVertex d = a;
				a.x += ox;
				a.y += oy;
				b.x += ox;
				b.y += oy;
				c.x -= ox;
				c.y -= oy;
				d.x -= ox;
				d.y -= oy;
				quad(a, b, c, d);
			}
		}
		else
		{
			for (const MeshVertex& point : m_Mesh)
			{
				MeshVertex a = point;
				MeshVertex b = point;
				MeshVertex c = point;
				MeshVertex d = point;
				float ox = m_PointSize / m_WindowSizeX;
				float oy = m_PointSize / m_WindowSizeY;
				a.x -= ox;
				a.y -= oy;
				b.x += ox;
				b.y -= oy;
				c.x += ox;
				c.y += oy;
				d.x -= ox;
				d.y += oy;
				quad(a, b, c, d);
			}
		}
		transform = Identity();
	}
	m_FrameTimings.meshBuildMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
	SubmitVertices(m_Triangles, transform);
}

void Renderer::DrawLabel(float x, float y, float z, const std::string& text)
{
	if (text.empty())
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
	// Snap the baseline to pixels to keep the small atlas font legible.
	sx = (std::round((sx + 1) * m_WindowSizeX * 0.5f) * 2 / m_WindowSizeX) - 1;
	sy = (std::round((sy + 1) * m_WindowSizeY * 0.5f) * 2 / m_WindowSizeY) - 1;
	float pixelX = 2.0f / m_WindowSizeX;
	float pixelY = 2.0f / m_WindowSizeY;
	m_Triangles.clear();
	for (unsigned char character : text)
	{
		unsigned int code = character >= FontFirstGlyph && character <= FontLastGlyph ? character : '?';
		if (code != ' ')
		{
			MeshVertex a = m_Vertex;
			a.x = sx;
			a.y = sy + m_FontAscent * pixelY;
			a.z = depth;
			a.u = float(code % FontColumns * FontCellSize) / FontAtlasWidth;
			a.v = float(code / FontColumns * FontCellSize) / FontAtlasHeight;
			MeshVertex b = a;
			b.x += FontAdvance * pixelX;
			b.u += float(FontAdvance) / FontAtlasWidth;
			MeshVertex c = b;
			c.y -= FontCellSize * pixelY;
			c.v += float(FontCellSize) / FontAtlasHeight;
			MeshVertex d = c;
			d.x = a.x;
			d.u = a.u;
			m_Triangles.insert(m_Triangles.end(), { a, b, c, a, c, d });
		}
		sx += FontAdvance * pixelX;
	}
	GLuint shader = m_ActiveShader;
	GLuint texture = m_Texture;
	UseShader(m_SurfaceShader);
	m_Texture = m_FontTexture;
	m_FrameTimings.textBuildMs += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - sectionStart).count();
	SubmitVertices(m_Triangles, Identity(), true);
	m_Texture = texture;
	UseShader(shader);
}
