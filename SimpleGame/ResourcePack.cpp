#include "stdafx.h"
#include "ResourcePack.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>

namespace
{
	bool ReadBytes(std::ifstream& input, void* data, size_t bytes)
	{
		return bool(input.read(static_cast<char*>(data), static_cast<std::streamsize>(bytes)));
	}

	bool ReadCount(std::ifstream& input, unsigned int& value, unsigned int maximum)
	{
		return ReadBytes(input, &value, sizeof(value)) && value <= maximum;
	}

	bool ReadName(std::ifstream& input, std::string& value)
	{
		unsigned int length = 0;
		if (!ReadCount(input, length, 128) || length == 0)
		{
			return false;
		}
		value.resize(length);
		return ReadBytes(input, &value[0], length) && value.find('\0') == std::string::npos;
	}

	bool FiniteMatrix(const ResourcePack::Matrix& matrix)
	{
		return std::all_of(matrix.begin(), matrix.end(), [](float value) { return std::isfinite(value); });
	}
}

bool ResourcePack::Load(const std::wstring& path)
{
	// Parse into a temporary pack, so failure cannot leave partially loaded data.
	ResourcePack loaded;
	std::ifstream input(path.c_str(), std::ios::binary | std::ios::ate);
	if (!input || input.tellg() < 24 || input.tellg() > 256 * 1024 * 1024)
	{
		return false;
	}
	input.seekg(0);
	char signature[8] = {};
	unsigned int version = 0;
	unsigned int count = 0;
	if (!ReadBytes(input, signature, sizeof(signature)) || std::string(signature, 8) != "SGRPACK1" ||
		!ReadCount(input, version, 2) || version == 0 || !ReadCount(input, loaded.m_TextureSize, 256) || loaded.m_TextureSize != 256 ||
		!ReadCount(input, loaded.m_TextureLayers, 64) || loaded.m_TextureLayers == 0 || !ReadCount(input, count, 512) || count == 0)
	{
		return false;
	}
	loaded.m_Pixels.resize(size_t(loaded.m_TextureSize) * loaded.m_TextureSize * loaded.m_TextureLayers * 4);
	loaded.m_TextureNames.resize(loaded.m_TextureLayers);
	for (std::string& name : loaded.m_TextureNames)
	{
		if (!ReadName(input, name))
		{
			return false;
		}
	}
	if (!ReadBytes(input, loaded.m_Pixels.data(), loaded.m_Pixels.size()))
	{
		return false;
	}
	for (unsigned int i = 0; i < count; ++i)
	{
		std::string name;
		Model model;
		unsigned int vertices = 0;
		unsigned int indices = 0;
		unsigned int clips = 0;
		if (!ReadName(input, name) || !ReadBytes(input, model.m_Bounds.data(), sizeof(float) * 6) ||
			(version >= 2 && !ReadName(input, model.m_AnimationSource)) ||
			!ReadCount(input, vertices, 500000) || vertices == 0 || !ReadCount(input, indices, 1500000) || indices == 0 || indices % 3 ||
			!ReadCount(input, model.m_BoneCount, 32) || !ReadCount(input, clips, 32) || (clips && !model.m_BoneCount))
		{
			return false;
		}
		if (model.m_AnimationSource == "-")
		{
			model.m_AnimationSource.clear();
		}
		for (int axis = 0; axis < 3; ++axis)
		{
			if (!std::isfinite(model.m_Bounds[axis]) || !std::isfinite(model.m_Bounds[axis + 3]) || model.m_Bounds[axis] > model.m_Bounds[axis + 3])
			{
				return false;
			}
		}
		model.m_Vertices.resize(vertices);
		model.m_Indices.resize(indices);
		model.m_IndexCount = indices;
		static_assert(sizeof(Vertex) == 21 * sizeof(float), "Resource vertex layout must match SGRPACK1");
		if (!ReadBytes(input, model.m_Vertices.data(), vertices * sizeof(Vertex)) ||
			!ReadBytes(input, model.m_Indices.data(), indices * sizeof(std::uint32_t)))
		{
			return false;
		}
		for (const Vertex& vertex : model.m_Vertices)
		{
			if (!std::isfinite(vertex.m_Layer) || vertex.m_Layer < 0 || vertex.m_Layer >= loaded.m_TextureLayers)
			{
				return false;
			}
			float sum = 0;
			for (int k = 0; k < 4; ++k)
			{
				if (!std::isfinite(vertex.m_Color[k]) || !std::isfinite(vertex.m_Weights[k]) || vertex.m_Weights[k] < 0 ||
					!std::isfinite(vertex.m_Joints[k]) || vertex.m_Joints[k] < 0 || vertex.m_Joints[k] >= (std::max)(1u, model.m_BoneCount))
				{
					return false;
				}
				sum += vertex.m_Weights[k];
			}
			for (int k = 0; k < 3; ++k)
			{
				if (!std::isfinite(vertex.m_Position[k]) || !std::isfinite(vertex.m_Normal[k]))
				{
					return false;
				}
			}
			if (!std::isfinite(vertex.m_Uv[0]) || !std::isfinite(vertex.m_Uv[1]) || std::abs(sum - 1) > 0.01f)
			{
				return false;
			}
		}
		for (std::uint32_t index : model.m_Indices)
		{
			if (index >= vertices)
			{
				return false;
			}
		}
		for (unsigned int c = 0; c < clips; ++c)
		{
			std::string clipName;
			Clip clip;
			unsigned int frames = 0;
			if (!ReadName(input, clipName) || !ReadCount(input, frames, 600) || frames < 2 ||
				!ReadBytes(input, &clip.m_Duration, sizeof(float)) || !std::isfinite(clip.m_Duration) || clip.m_Duration <= 0 || clip.m_Duration > 20)
			{
				return false;
			}
			clip.m_Frames.resize(frames);
			for (Frame& frame : clip.m_Frames)
			{
				frame.m_Bones.resize(model.m_BoneCount);
				if (!ReadBytes(input, frame.m_Bones.data(), model.m_BoneCount * sizeof(Matrix)) ||
					!ReadBytes(input, frame.m_Hand.data(), sizeof(Matrix)) || !FiniteMatrix(frame.m_Hand))
				{
					return false;
				}
				for (const Matrix& bone : frame.m_Bones)
				{
					if (!FiniteMatrix(bone))
					{
						return false;
					}
				}
			}
			if (!model.m_Clips.emplace(clipName, std::move(clip)).second)
			{
				return false;
			}
		}
		if (!loaded.m_Models.emplace(name, std::move(model)).second)
		{
			return false;
		}
	}
	if (input.peek() != std::char_traits<char>::eof())
	{
		return false;
	}
	for (const auto& item : loaded.m_Models)
	{
		const Model& model = item.second;
		if (!model.m_AnimationSource.empty())
		{
			const Model* library = loaded.Find(model.m_AnimationSource);
			if (!library || !library->m_AnimationSource.empty() || library->m_Clips.empty() ||
				model.m_BoneCount == 0 || model.m_BoneCount != library->m_BoneCount || !model.m_Clips.empty())
			{
				return false;
			}
		}
	}
	*this = std::move(loaded);
	return true;
}

const ResourcePack::Model* ResourcePack::Find(const std::string& name) const
{
	auto found = m_Models.find(name);
	return found != m_Models.end() ? &found->second : nullptr;
}

const std::map<std::string, ResourcePack::Clip>& ResourcePack::ClipsFor(const Model& model) const
{
	const Model* library = model.m_AnimationSource.empty() ? nullptr : Find(model.m_AnimationSource);
	return library ? library->m_Clips : model.m_Clips;
}
