#pragma once

#include <GL/glew.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct stbtt_fontinfo;

class TextFont
{
public:
	struct Glyph
	{
		GLuint m_Texture = 0;
		int m_Index = 0;
		float m_Advance = 0;
		int m_Left = 0;
		int m_Top = 0;
		int m_Width = 0;
		int m_Height = 0;
		float m_U0 = 0;
		float m_V0 = 0;
		float m_U1 = 0;
		float m_V1 = 0;
	};

	struct Placement
	{
		Glyph* m_Glyph;
		float m_X;
		float m_Y;
	};

	TextFont();
	~TextFont();
	bool Load(const wchar_t* path);
	bool IsLoaded() const { return m_Font != nullptr; }
	float Measure(const std::string& text);
	void Layout(const std::string& text, float maxWidth, std::vector<Placement>& placements);

private:
	struct Page
	{
		GLuint m_Texture = 0;
		int m_X = 0;
		int m_Y = 0;
		int m_RowHeight = 0;
	};

	Glyph& GetGlyph(int codepoint);
	void UploadGlyph(Glyph& glyph);
	float Kerning(const Glyph* left, const Glyph& right) const;

	std::vector<unsigned char> m_Data;
	std::unique_ptr<stbtt_fontinfo> m_Font;
	std::unordered_map<int, Glyph> m_Glyphs;
	std::vector<Page> m_Pages;
	float m_Scale = 0;
	float m_LineHeight = 0;
};
