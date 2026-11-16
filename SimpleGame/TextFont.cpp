#include "stdafx.h"
#include "TextFont.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <utility>

#define STB_TRUETYPE_IMPLEMENTATION
#include "Dependencies/stb/stb_truetype.h"

namespace
{
	constexpr int AtlasSize = 512;
	constexpr float FontSize = 15;
	constexpr int Replacement = 0xfffd;

	int NextCodepoint(const std::string& text, size_t& offset)
	{
		unsigned char first = text[offset++];
		if (first < 0x80)
		{
			return first;
		}
		if (first < 0xc2 || first > 0xf4)
		{
			return Replacement;
		}
		int length = first < 0xe0 ? 2 : first < 0xf0 ? 3 : 4;
		int value = first & (0x7f >> length);
		for (int i = 1; i < length; ++i)
		{
			if (offset == text.size())
			{
				return Replacement;
			}
			unsigned char next = text[offset];
			if ((next & 0xc0) != 0x80)
			{
				return Replacement;
			}
			value = (value << 6) | (next & 0x3f);
			++offset;
		}
		const int minimum[] = { 0, 0, 0x80, 0x800, 0x10000 };
		if (value < minimum[length] || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff))
		{
			return Replacement;
		}
		return value;
	}

	bool IsSpace(int codepoint)
	{
		return codepoint == ' ' || codepoint == '\t' || codepoint == 0x3000;
	}
}

TextFont::TextFont() = default;

TextFont::~TextFont()
{
	for (const Page& page : m_Pages)
	{
		glDeleteTextures(1, &page.m_Texture);
	}
}

bool TextFont::Load(const wchar_t* path)
{
	std::ifstream input(path, std::ios::binary);
	if (!input)
	{
		return false;
	}
	m_Data.assign(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
	auto font = std::make_unique<stbtt_fontinfo>();
	// The renderer loads the bundled static OpenType font.
	if (m_Data.size() < 12 || !stbtt_InitFont(font.get(), m_Data.data(), 0) ||
		!stbtt_FindGlyphIndex(font.get(), 0xac00))
	{
		return false;
	}
	m_Font = std::move(font);
	m_Scale = stbtt_ScaleForMappingEmToPixels(m_Font.get(), FontSize);
	int ascent = 0;
	int descent = 0;
	int gap = 0;
	stbtt_GetFontVMetrics(m_Font.get(), &ascent, &descent, &gap);
	m_LineHeight = std::ceil((ascent - descent + gap) * m_Scale);
	return true;
}

TextFont::Glyph& TextFont::GetGlyph(int codepoint)
{
	if (codepoint == '\t')
	{
		codepoint = ' ';
	}
	auto found = m_Glyphs.find(codepoint);
	if (found != m_Glyphs.end())
	{
		return found->second;
	}

	Glyph glyph;
	glyph.m_Index = stbtt_FindGlyphIndex(m_Font.get(), codepoint);
	if (glyph.m_Index == 0)
	{
		glyph.m_Index = stbtt_FindGlyphIndex(m_Font.get(), Replacement);
	}
	int advance = 0;
	int right = 0;
	int bottom = 0;
	stbtt_GetGlyphHMetrics(m_Font.get(), glyph.m_Index, &advance, nullptr);
	stbtt_GetGlyphBitmapBox(m_Font.get(), glyph.m_Index, m_Scale, m_Scale, &glyph.m_Left, &glyph.m_Top, &right, &bottom);
	glyph.m_Advance = advance * m_Scale;
	glyph.m_Width = right - glyph.m_Left;
	glyph.m_Height = bottom - glyph.m_Top;
	return m_Glyphs.emplace(codepoint, glyph).first->second;
}

void TextFont::UploadGlyph(Glyph& glyph)
{
	const int width = glyph.m_Width + 2;
	const int height = glyph.m_Height + 2;
	if (width > AtlasSize || height > AtlasSize)
	{
		return;
	}
	GLint previousTexture = 0;
	GLint previousAlignment = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlignment);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	if (!m_Pages.empty() && m_Pages.back().m_X + width > AtlasSize)
	{
		Page& page = m_Pages.back();
		page.m_X = 0;
		page.m_Y += page.m_RowHeight;
		page.m_RowHeight = 0;
	}
	if (m_Pages.empty() || m_Pages.back().m_Y + height > AtlasSize)
	{
		m_Pages.emplace_back();
		Page& page = m_Pages.back();
		glGenTextures(1, &page.m_Texture);
		glBindTexture(GL_TEXTURE_2D, page.m_Texture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, AtlasSize, AtlasSize, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	}
	Page& page = m_Pages.back();
	// Leave one transparent texel around each glyph for linear filtering.
	std::vector<unsigned char> coverage(size_t(width) * height);
	stbtt_MakeGlyphBitmap(m_Font.get(), coverage.data() + width + 1, glyph.m_Width, glyph.m_Height,
		width, m_Scale, m_Scale, glyph.m_Index);
	glBindTexture(GL_TEXTURE_2D, page.m_Texture);
	glTexSubImage2D(GL_TEXTURE_2D, 0, page.m_X, page.m_Y, width, height, GL_RED, GL_UNSIGNED_BYTE, coverage.data());
	glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlignment);
	glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
	glyph.m_Texture = page.m_Texture;
	glyph.m_U0 = float(page.m_X + 1) / AtlasSize;
	glyph.m_V0 = float(page.m_Y + 1) / AtlasSize;
	glyph.m_U1 = float(page.m_X + 1 + glyph.m_Width) / AtlasSize;
	glyph.m_V1 = float(page.m_Y + 1 + glyph.m_Height) / AtlasSize;
	page.m_X += width;
	page.m_RowHeight = (std::max)(page.m_RowHeight, height);
}

float TextFont::Kerning(const Glyph* left, const Glyph& right) const
{
	return left ? stbtt_GetGlyphKernAdvance(m_Font.get(), left->m_Index, right.m_Index) * m_Scale : 0;
}

float TextFont::Measure(const std::string& text)
{
	float width = 0;
	const Glyph* previous = nullptr;
	for (size_t offset = 0; offset < text.size();)
	{
		int codepoint = NextCodepoint(text, offset);
		if (codepoint == '\r' || codepoint == '\n')
		{
			break;
		}
		const Glyph& glyph = GetGlyph(codepoint);
		width += Kerning(previous, glyph) + glyph.m_Advance * (codepoint == '\t' ? 4 : 1);
		previous = &glyph;
	}
	return width;
}

void TextFont::Layout(const std::string& text, float maxWidth, std::vector<Placement>& placements)
{
	placements.clear();
	float y = 0;
	for (size_t lineStart = 0; lineStart < text.size();)
	{
		size_t offset = lineStart;
		size_t breakOffset = lineStart;
		size_t breakPlacement = placements.size();
		float x = 0;
		bool previousSpace = false;
		const Glyph* previous = nullptr;
		while (offset < text.size())
		{
			size_t start = offset;
			int codepoint = NextCodepoint(text, offset);
			if (codepoint == '\r' || codepoint == '\n')
			{
				if (codepoint == '\r' && offset < text.size() && text[offset] == '\n')
				{
					++offset;
				}
				break;
			}
			bool space = IsSpace(codepoint);
			if ((space && previous) || previousSpace)
			{
				breakOffset = space ? offset : start;
				breakPlacement = placements.size();
			}
			Glyph& glyph = GetGlyph(codepoint);
			float position = x + Kerning(previous, glyph);
			float advance = glyph.m_Advance * (codepoint == '\t' ? 4 : 1);
			if (previous && position + advance > maxWidth)
			{
				if (breakOffset > lineStart)
				{
					offset = breakOffset;
					placements.resize(breakPlacement);
				}
				else
				{
					// Break an overlong word at a UTF-8 character boundary.
					offset = start;
				}
				break;
			}
			if (glyph.m_Width > 0 && glyph.m_Height > 0)
			{
				placements.push_back({ &glyph, position, y });
			}
			x = position + advance;
			previousSpace = space;
			previous = &glyph;
		}
		lineStart = offset;
		y += m_LineHeight;
	}
	for (const Placement& placement : placements)
	{
		Glyph& glyph = *placement.m_Glyph;
		if (glyph.m_Texture == 0)
		{
			UploadGlyph(glyph);
		}
	}
}
