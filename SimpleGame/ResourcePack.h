#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Prepared from Resource/IndustrialLowPoly GLBs by tools/prepare_resources.py.
// Matrices use OpenGL column-major storage, Z up and -Y forward.
class ResourcePack
{
public:
	using Matrix = std::array<float, 16>;
	struct Vertex
	{
		float m_Position[3];
		float m_Normal[3];
		float m_Uv[2];
		float m_Color[4];
		float m_Layer;
		float m_Joints[4];
		float m_Weights[4];
	};
	struct Frame
	{
		std::vector<Matrix> m_Bones;
		Matrix m_Hand;
	};
	struct Clip
	{
		float m_Duration = 0;
		std::vector<Frame> m_Frames;
	};
	struct Model
	{
		std::array<float, 6> m_Bounds;
		std::vector<Vertex> m_Vertices;
		std::vector<std::uint32_t> m_Indices;
		std::map<std::string, Clip> m_Clips;
		std::string m_AnimationSource;
		unsigned int m_BoneCount = 0;
		unsigned int m_FirstIndex = 0;
		unsigned int m_IndexCount = 0;
	};
	bool Load(const std::wstring& path);
	const Model* Find(const std::string& name) const;
	const std::map<std::string, Clip>& ClipsFor(const Model& model) const;
	std::map<std::string, Model> m_Models;
	std::vector<unsigned char> m_Pixels;
	std::vector<std::string> m_TextureNames;
	unsigned int m_TextureSize = 0;
	unsigned int m_TextureLayers = 0;
};
