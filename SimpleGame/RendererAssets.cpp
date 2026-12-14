#include "stdafx.h"
#define NOMINMAX
#include <windows.h>
#include "Renderer.h"
#include "ResourceBindings.h"
#include "CityLayout.h"
#include "ProfileLog.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>

void Renderer::Scale(float x, float y, float z)
{
	Matrix scale = Identity();
	scale[0] = x;
	scale[5] = y;
	scale[10] = z;
	m_Transform = Multiply(m_Transform, scale);
}

const ResourcePack::Model* Renderer::CityModel(const std::string& name, float scale) const
{
	const auto* model = m_Resources.Find(name);
	if (model && name.compare(0, 2, "C_") == 0)
	{
		const auto& bounds = model->m_Bounds;
		float extent = (std::max)(bounds[5] - bounds[2], (std::max)(bounds[3] - bounds[0], bounds[4] - bounds[1]));
		if (extent * scale * CameraScale() < 48)
		{
			const auto* lod = m_Resources.Find(name + "_LOD1");
			if (lod) return lod;
		}
	}
	return model;
}

void Renderer::BuildCityDetailMeshes()
{
	m_CityDetailModels.clear();
	// Bake only static, walkable detail into cell meshes. Solid props remain
	// individual obstacles so collision, occlusion and shadows stay consistent.
	for (const CityLayout::Detail& detail : CityLayout::Details)
	{
		const auto* model = m_Resources.Find(std::string(detail.m_Model) + "_LOD1");
		if (!model) model = m_Resources.Find(detail.m_Model);
		if (!model) continue;
		int x = (std::max)(0, (std::min)(CellColumns - 1, int(detail.m_Position.x / 40)));
		int y = (std::max)(0, (std::min)(CellRows - 1, int(detail.m_Position.y / 40)));
		std::string name = "CityDetails_" + std::to_string(y * CellColumns + x);
		auto entry = m_Resources.m_Models.emplace(name, ResourcePack::Model());
		if (entry.second) m_CityDetailModels.push_back(name);
		auto& batch = entry.first->second;
		std::uint32_t first = static_cast<std::uint32_t>(batch.m_Vertices.size());
		for (std::uint32_t index : model->m_Indices) batch.m_Indices.push_back(first + index);
		float angle = detail.m_Yaw * 0.0174532925f;
		float cosine = std::cos(angle);
		float sine = std::sin(angle);
		for (auto vertex : model->m_Vertices)
		{
			float px = vertex.m_Position[0];
			float py = vertex.m_Position[1];
			vertex.m_Position[0] = detail.m_Position.x + (px * cosine - py * sine) * detail.m_Scale;
			vertex.m_Position[1] = detail.m_Position.y + (px * sine + py * cosine) * detail.m_Scale;
			vertex.m_Position[2] = detail.m_Z + vertex.m_Position[2] * detail.m_Scale;
			float nx = vertex.m_Normal[0];
			float ny = vertex.m_Normal[1];
			vertex.m_Normal[0] = nx * cosine - ny * sine;
			vertex.m_Normal[1] = nx * sine + ny * cosine;
			for (int axis = 0; axis < 3; ++axis)
			{
				if (batch.m_Vertices.empty())
				{
					batch.m_Bounds[axis] = vertex.m_Position[axis];
					batch.m_Bounds[axis + 3] = vertex.m_Position[axis];
				}
				else
				{
					batch.m_Bounds[axis] = (std::min)(batch.m_Bounds[axis], vertex.m_Position[axis]);
					batch.m_Bounds[axis + 3] = (std::max)(batch.m_Bounds[axis + 3], vertex.m_Position[axis]);
				}
			}
			batch.m_Vertices.push_back(vertex);
		}
		batch.m_IndexCount = static_cast<unsigned int>(batch.m_Indices.size());
	}
}

void Renderer::CreateResourcePipeline()
{
	wchar_t executable[MAX_PATH] = {};
	GetModuleFileNameW(nullptr, executable, MAX_PATH);
	std::wstring directory(executable);
	directory = directory.substr(0, directory.find_last_of(L"\\/") + 1);
	const std::wstring paths[] = { directory + L"Resource/Runtime/game-assets.sgr",
		L"../Resource/Runtime/game-assets.sgr", L"Resource/Runtime/game-assets.sgr" };
	bool loaded = false;
	for (const std::wstring& path : paths)
	{
		if (m_Resources.Load(path))
		{
			ResourcePack scooter;
			const std::wstring folder = path.substr(0, path.find_last_of(L"\\/") + 1);
			if (!scooter.Load(folder + L"scooter.sgr") || scooter.m_TextureNames != std::vector<std::string>{ "white" } ||
				m_Resources.m_TextureNames.front() != "white")
			{
				std::cerr << "Missing or incompatible scooter.sgr beside the city resource pack.\n";
				continue;
			}
			for (auto& part : scooter.m_Models)
			{
				m_Resources.m_Models.emplace(part.first, std::move(part.second));
			}
			loaded = true;
			break;
		}
	}
	if (!loaded)
	{
		std::cerr << "Resource/Runtime/game-assets.sgr is missing or invalid. Run python tools/prepare_resources.py from the repository root.\n";
		return;
	}
	const char* required[] = { "H_Civilian", "H_Worker", "H_Security", "H_Survivor", "N_Ground_Soil_2x2", "P_Streetlight",
		"NPC_Sinhang_Resident", "NPC_Ironworks_Mechanic", "NPC_Market_Shopkeeper", "NPC_Harbor_Fisher",
		"N_AshTree", "N_PineTree", "N_DeadTree", "N_Rock_1", "N_Rock_2", "N_Rock_3", "N_Water_2x2", "N_CanalWater_2x2",
		"P_ConcreteBarrier", "P_Crate_Wood", "N_Log", "G_Camera", "G_Bag", "G_Pistol", "G_Baton", "G_Car", "G_Cargo",
		"ScooterBody", "ScooterFrontWheel", "ScooterRearWheel", "ScooterRider",
		"G_Bench", "G_FieldQuarters", "V_PhoneRelay", "V_Checkpoint_Barrier", "R_Handset", "R_CarryBox", "G_Medicine", "G_Ammunition", "G_Crystal", "G_Planter", "G_Chimney", "G_Wall" };
	for (const char* name : required)
	{
		const ResourcePack::Model* model = m_Resources.Find(name);
		if (!model)
		{
			std::cerr << "Required Resource model missing: " << name << '\n';
			return;
		}
		if (name[0] == 'H')
		{
			const char* clips[] = { "H_Idle", "H_Walk", "H_Run", "H_Attack", "H_TurnBase", "H_Surrender", "H_AimIdle", "H_AimWalk", "H_AimRun",
				"H_WorkIdle", "H_Talk", "H_CarryWalk", "H_GuardIdle", "H_PhoneCall", "H_Shelter" };
			for (const char* clip : clips)
			{
				if (!m_Resources.ClipsFor(*model).count(clip) || model->m_BoneCount == 0)
				{
					std::cerr << "Required Resource animation missing: " << name << '/' << clip << '\n';
					return;
				}
			}
		}
	}
	for (const auto& binding : DistrictResources::Buildings)
	{
		if (!m_Resources.Find(binding.m_Model))
		{
			std::cerr << "Required district model missing: " << binding.m_Model << '\n';
			return;
		}
	}
	for (int district = 0; district < 5; ++district)
	{
		for (int slot = 0; slot < 20; ++slot)
		{
			std::string name = "R_Resident_" + std::to_string(district) + "_" + std::to_string(slot);
			if (!m_Resources.Find(name))
			{
				std::cerr << "Using H_Civilian for missing resident model: " << name << '\n';
			}
		}
		for (int slot = 0; slot < 6; ++slot)
		{
			std::string suffix = std::to_string(district + 1) + "_" + std::to_string(slot);
			if (!m_Resources.Find("R_Field_" + suffix) || (slot < 4 && !m_Resources.Find("R_Garrison_" + suffix)))
			{
				std::cerr << "Required faction appearance missing: " << suffix << '\n';
				return;
			}
		}
	}
	for (const auto& binding : DistrictResources::CityModels)
	{
		if (!m_Resources.Find(binding.m_Model) || !m_Resources.Find(std::string(binding.m_Model) + "_LOD1"))
		{
			std::cerr << "Required city model/LOD missing: " << binding.m_Model << '\n';
			return;
		}
	}
	BuildCityDetailMeshes();
	m_ResourceShader = LoadShader("Resource.vs", "Resource.fs");
	if (!m_ResourceShader)
	{
		return;
	}
	m_ResourceMvpUniform = glGetUniformLocation(m_ResourceShader, "u_Mvp");
	m_ResourceNormalUniform = glGetUniformLocation(m_ResourceShader, "u_NormalMatrix");
	m_ResourceBonesUniform = glGetUniformLocation(m_ResourceShader, "u_Bones[0]");
	m_ResourceSkinnedUniform = glGetUniformLocation(m_ResourceShader, "u_Skinned");
	m_ResourceTintUniform = glGetUniformLocation(m_ResourceShader, "u_Tint");
	m_HitFlashUniform = glGetUniformLocation(m_ResourceShader, "u_HitFlash");
	m_PlayerCutawayUniform = glGetUniformLocation(m_ResourceShader, "u_PlayerCutaway");
	m_CharacterLampsUniform = glGetUniformLocation(m_ResourceShader, "u_CharacterLamps[0]");
	m_LampModelViewUniform = glGetUniformLocation(m_ResourceShader, "u_LampModelView");
	m_SunUniform = glGetUniformLocation(m_ResourceShader, "u_Sun");
	m_RowHouseWindowsUniform = glGetUniformLocation(m_ResourceShader, "u_RowHouseWindows");
	const auto& names = m_Resources.m_TextureNames;
	const auto atlas = std::find(names.begin(), names.end(), "City_SharedAtlas");
	if (atlas != names.end()) m_CityAtlasLayer = static_cast<int>(atlas - names.begin());
	m_SkyUpUniform = glGetUniformLocation(m_ResourceShader, "u_SkyUp");
	std::vector<ResourcePack::Vertex> vertices;
	std::vector<std::uint32_t> indices;
	for (auto& item : m_Resources.m_Models)
	{
		ResourcePack::Model& model = item.second;
		if (item.first == "N_Ground_Soil_2x2")
		{
			for (std::uint32_t index : model.m_Indices)
			{
				const auto& vertex = model.m_Vertices[index];
				m_GroundTile.push_back({ vertex.m_Position[0] * 0.5f, vertex.m_Position[1] * 0.5f, 0,
					vertex.m_Uv[0], vertex.m_Uv[1], 1, 1, 1, 1 });
			}
		}
		model.m_FirstIndex = static_cast<unsigned int>(indices.size());
		for (std::uint32_t index : model.m_Indices)
		{
			indices.push_back(index + static_cast<std::uint32_t>(vertices.size()));
		}
		vertices.insert(vertices.end(), model.m_Vertices.begin(), model.m_Vertices.end());
		std::vector<ResourcePack::Vertex>().swap(model.m_Vertices);
		std::vector<std::uint32_t>().swap(model.m_Indices);
	}
	glGenVertexArrays(1, &m_ResourceVertexArray);
	glGenBuffers(1, &m_ResourceVertexBuffer);
	glGenBuffers(1, &m_ResourceIndexBuffer);
	BindVertexStream(m_ResourceVertexArray, m_ResourceVertexBuffer);
	glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(ResourcePack::Vertex), vertices.data(), GL_STATIC_DRAW);
	glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ResourceIndexBuffer);
	glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(std::uint32_t), indices.data(), GL_STATIC_DRAW);
	const int sizes[] = { 3, 3, 2, 4, 1, 4, 4 };
	const size_t offsets[] = { offsetof(ResourcePack::Vertex, m_Position), offsetof(ResourcePack::Vertex, m_Normal),
		offsetof(ResourcePack::Vertex, m_Uv), offsetof(ResourcePack::Vertex, m_Color), offsetof(ResourcePack::Vertex, m_Layer),
		offsetof(ResourcePack::Vertex, m_Joints), offsetof(ResourcePack::Vertex, m_Weights) };
	for (GLuint i = 0; i < 7; ++i)
	{
		glEnableVertexAttribArray(i);
		glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(ResourcePack::Vertex), reinterpret_cast<void*>(offsets[i]));
	}
	glGenTextures(1, &m_ResourceTexture);
	glActiveTexture(GL_TEXTURE1);
	glBindTexture(GL_TEXTURE_2D_ARRAY, m_ResourceTexture);
	glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_SRGB8_ALPHA8, m_Resources.m_TextureSize, m_Resources.m_TextureSize,
		m_Resources.m_TextureLayers, 0, GL_RGBA, GL_UNSIGNED_BYTE, m_Resources.m_Pixels.data());
	glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glActiveTexture(GL_TEXTURE0);
	UseShader(m_ResourceShader);
	glUniform1i(glGetUniformLocation(m_ResourceShader, "u_Atlas"), 1);
	UseShader(0);
	std::cerr << "Loaded " << m_Resources.m_Models.size() << " Resource models with skeletal animation.\n";
}

void Renderer::ReleaseResourcePipeline()
{
	glDeleteVertexArrays(1, &m_ResourceVertexArray);
	glDeleteBuffers(1, &m_ResourceVertexBuffer);
	glDeleteBuffers(1, &m_ResourceIndexBuffer);
	glDeleteTextures(1, &m_ResourceTexture);
	glDeleteProgram(m_ResourceShader);
}

void Renderer::SampleResourcePose(const ResourcePack::Model& model, const std::string& clipName, float phase,
	std::vector<Matrix>& bones, Matrix& hand) const
{
	bones.assign(model.m_BoneCount, Identity());
	hand = Identity();
	const auto& clips = m_Resources.ClipsFor(model);
	auto found = clips.find(clipName);
	if (found == clips.end())
	{
		return;
	}
	const ResourcePack::Clip& clip = found->second;
	float frame = (std::max)(0.0f, (std::min)(1.0f, phase)) * (clip.m_Frames.size() - 1);
	size_t first = static_cast<size_t>(frame);
	size_t second = (std::min)(first + 1, clip.m_Frames.size() - 1);
	float blend = frame - first;
	for (size_t i = 0; i < bones.size(); ++i)
	{
		for (int k = 0; k < 16; ++k)
		{
			bones[i][k] = clip.m_Frames[first].m_Bones[i][k] * (1 - blend) + clip.m_Frames[second].m_Bones[i][k] * blend;
		}
	}
	for (int k = 0; k < 16; ++k)
	{
		hand[k] = clip.m_Frames[first].m_Hand[k] * (1 - blend) + clip.m_Frames[second].m_Hand[k] * blend;
	}
}

Renderer::CharacterLights Renderer::LightsForCharacter(Vec2 position) const
{
	CharacterLights lights = {};
	if (m_StreetlightIntensity <= 0) return lights;
	const StreetlightHead* closest[2] = {};
	float distances[2] = { 1.0f, 1.0f };
	for (const StreetlightHead& head : m_StreetlightHeads)
	{
		// Match the footprint of the outer ground glow.
		const float dx = (head.position.x - position.x) / 8.0f;
		const float dy = (head.position.y - position.y) / 7.0f;
		const float distance = dx * dx + dy * dy;
		if (distance >= distances[1]) continue;
		int slot = 1;
		if (distance < distances[0])
		{
			closest[1] = closest[0];
			distances[1] = distances[0];
			slot = 0;
		}
		closest[slot] = &head;
		distances[slot] = distance;
	}
	// Called before the character transform, in the same view space as the shader normals.
	for (int slot = 0; slot < 2 && closest[slot]; ++slot)
	{
		const StreetlightHead& head = *closest[slot];
		for (int axis = 0; axis < 3; ++axis)
		{
			lights[4 * slot + axis] = m_Transform[axis] * head.position.x + m_Transform[4 + axis] * head.position.y
				+ m_Transform[8 + axis] * head.height + m_Transform[12 + axis];
		}
		const float fade = 1.0f - distances[slot];
		lights[4 * slot + 3] = fade * fade * m_StreetlightIntensity;
	}
	return lights;
}

void Renderer::SubmitResource(const ResourcePack::Model& model, const std::vector<Matrix>* bones,
	float alpha, float r, float g, float b, float hitFlash, const CharacterLights* lights, const Vec2* rowHousePosition)
{
	UseShader(m_ResourceShader);
	Matrix transform = Multiply(m_Projection, m_Transform);
	glUniformMatrix4fv(m_ResourceMvpUniform, 1, GL_FALSE, transform.data());
	// Inverse transpose once per object, rather than in every vertex invocation.
	float a = m_Transform[0];
	float b0 = m_Transform[4];
	float c = m_Transform[8];
	float d = m_Transform[1];
	float e = m_Transform[5];
	float f = m_Transform[9];
	float g0 = m_Transform[2];
	float h = m_Transform[6];
	float i = m_Transform[10];
	float determinant = a * (e * i - f * h) - b0 * (d * i - f * g0) + c * (d * h - e * g0);
	float inverse = std::abs(determinant) > 0.000001f ? 1 / determinant : 0;
	float normal[] = { (e * i - f * h) * inverse, (c * h - b0 * i) * inverse, (b0 * f - c * e) * inverse,
		(f * g0 - d * i) * inverse, (a * i - c * g0) * inverse, (c * d - a * f) * inverse,
		(d * h - e * g0) * inverse, (b0 * g0 - a * h) * inverse, (a * e - b0 * d) * inverse };
	glUniformMatrix3fv(m_ResourceNormalUniform, 1, GL_FALSE, normal);
	glUniform1i(m_ResourceSkinnedUniform, bones && !bones->empty());
	if (bones && !bones->empty())
	{
		glUniformMatrix4fv(m_ResourceBonesUniform, static_cast<GLsizei>(bones->size()), GL_FALSE, bones->front().data());
	}
	const bool lit = lights && (*lights)[3] > 0;
	if (lit)
	{
		glUniform4fv(m_CharacterLampsUniform, 2, lights->data());
		glUniformMatrix4fv(m_LampModelViewUniform, 1, GL_FALSE, m_Transform.data());
	}
	const bool drawWindows = rowHousePosition && m_CityAtlasLayer > 0 && m_Daylight < 1.0f;
	if (drawWindows)
	{
		glUniform3f(m_RowHouseWindowsUniform, rowHousePosition->x, rowHousePosition->y, static_cast<float>(m_CityAtlasLayer));
	}
	glUniform4f(m_ResourceTintUniform, r, g, b, alpha);
	if (hitFlash > 0)
	{
		glUniform1f(m_HitFlashUniform, hitFlash);
	}
	BindVertexStream(m_ResourceVertexArray, m_ResourceVertexBuffer);
	glDrawElements(GL_TRIANGLES, model.m_IndexCount, GL_UNSIGNED_INT,
		reinterpret_cast<void*>(size_t(model.m_FirstIndex) * sizeof(std::uint32_t)));
	if (hitFlash > 0)
	{
		glUniform1f(m_HitFlashUniform, 0);
	}
	if (drawWindows)
	{
		glUniform3f(m_RowHouseWindowsUniform, 0, 0, 0);
	}
	if (lit)
	{
		const CharacterLights off = {};
		glUniform4fv(m_CharacterLampsUniform, 2, off.data());
	}
	++m_DrawCalls;
	ProfileLog::Get().Count("render.resource_objects");
	ProfileLog::Get().Count("render.vertices", model.m_IndexCount);
	UseShader(0);
}

void Renderer::Resource(const std::string& name, float x, float y, float z, float width, float depth, float height,
	float yaw, float alpha, float phase)
{
	const ResourcePack::Model* model = m_Resources.Find(name);
	if (!model)
	{
		return;
	}
	const auto& bounds = model->m_Bounds;
	PushTransform();
	Translate(x, y, z);
	bool tree = name == "N_AshTree" || name == "N_PineTree" || name == "N_DeadTree";
	if (tree)
	{
		float wind = 0.024f * std::sin(m_ResourceTime * 1.18f + x * 0.063f + y * 0.035f)
			+ 0.010f * std::sin(m_ResourceTime * 2.31f + phase);
		Matrix bend = Identity();
		bend[8] = wind;
		bend[9] = wind * 0.45f;
		m_Transform = Multiply(m_Transform, bend);
	}
	Rotate(yaw, 0, 0, 1);
	Scale(width / (std::max)(0.001f, bounds[3] - bounds[0]), depth / (std::max)(0.001f, bounds[4] - bounds[1]),
		height / (std::max)(0.001f, bounds[5] - bounds[2]));
	bool rooted = tree || name == "P_Streetlight";
	Translate(rooted ? 0 : -(bounds[0] + bounds[3]) * 0.5f, rooted ? 0 : -(bounds[1] + bounds[4]) * 0.5f, -bounds[2]);
	std::vector<Matrix> bones;
	Matrix hand;
	const auto& clips = m_Resources.ClipsFor(*model);
	if (!clips.empty())
	{
		const auto& clip = *clips.begin();
		float cycle = (m_ResourceTime + phase) / clip.second.m_Duration;
		SampleResourcePose(*model, clip.first, cycle - std::floor(cycle), bones, hand);
	}
	SubmitResource(*model, bones.empty() ? nullptr : &bones, alpha);
	PopTransform();
}

void Renderer::Mechanism(const Obstacle& obstacle, bool open, float yaw, float alpha)
{
	const ResourcePack::Model* model = m_Resources.Find(obstacle.m_Style == 10 ? "V_PhoneRelay" : "V_Checkpoint_Barrier");
	if (!model)
	{
		return;
	}
	float target = open ? 1.0f : 0;
	auto found = m_MechanismPoses.emplace(&obstacle, target);
	float& phase = found.first->second;
	float step = m_ResourceDelta / 0.35f;
	phase += (std::max)(-step, (std::min)(step, target - phase));
	std::vector<Matrix> bones;
	Matrix hand;
	const auto& clips = m_Resources.ClipsFor(*model);
	if (clips.empty())
	{
		return;
	}
	SampleResourcePose(*model, clips.begin()->first, phase, bones, hand);
	PushTransform();
	Translate(obstacle.m_Position.x, obstacle.m_Position.y, 0);
	Rotate(yaw, 0, 0, 1);
	Scale(1.4f, 1.4f, 1.4f);
	SubmitResource(*model, &bones, alpha);
	PopTransform();
}

void Renderer::DrawScooter(const ScooterState& scooter)
{
	if (!m_ResourceVertexArray) return;
	const CharacterLights riderLights = scooter.m_Ridden ? LightsForCharacter(scooter.m_Position) : CharacterLights{};
	PushTransform();
	Translate(scooter.m_Position.x, scooter.m_Position.y, 0.18f);
	Rotate(scooter.m_Heading * 57.2957795f + 90, 0, 0, 1);
	Scale(ScooterState::ModelScale, ScooterState::ModelScale, ScooterState::ModelScale);
	// Both tire contact points lie on the model's local Y axis at ground height.
	Rotate(scooter.m_LeanDegrees, 0, 1, 0);
	if (scooter.m_ImpactTime > 0)
	{
		const float remaining = scooter.m_ImpactTime / ScooterState::ImpactDuration;
		Translate(0, -0.63f, 0);
		Rotate(5.0f * std::sin(remaining * 3.14159265f), 1, 0, 0);
		Translate(0, 0.63f, 0);
	}
	SubmitResource(*m_Resources.Find("ScooterBody"));
	for (int end : { -1, 1 })
	{
		PushTransform();
		Translate(0, end * 0.63f, 0.25f);
		Rotate(scooter.m_WheelAngle * 57.2957795f, 1, 0, 0);
		SubmitResource(*m_Resources.Find(end < 0 ? "ScooterFrontWheel" : "ScooterRearWheel"));
		PopTransform();
	}
	if (scooter.m_Ridden)
	{
		SubmitResource(*m_Resources.Find("ScooterRider"), nullptr, 1, 1, 1, 1, 0, &riderLights);
	}
	PopTransform();
}

namespace
{
	using SkinMatrix = ResourcePack::Matrix;

	// The palette maps rest-space geometry into the animated pose. Anchor each
	// segment at its parent's posed joint, keeping knee and ankle seams joined.
	SkinMatrix PoseLegJoint(const SkinMatrix& parent, float x, float y, float z, float pitch, float roll)
	{
		const float cp = std::cos(pitch);
		const float sp = std::sin(pitch);
		const float cr = std::cos(roll);
		const float sr = std::sin(roll);
		SkinMatrix pose = { cr, 0, -sr, 0, sr * sp, cp, cr * sp, 0,
			sr * cp, -sp, cr * cp, 0, 0, 0, 0, 1 };
		for (int axis = 0; axis < 3; ++axis)
		{
			pose[12 + axis] = parent[12 + axis] + (parent[axis] - pose[axis]) * x
				+ (parent[4 + axis] - pose[4 + axis]) * y + (parent[8 + axis] - pose[8 + axis]) * z;
		}
		return pose;
	}

	void BlendDirectionalLegs(std::vector<SkinMatrix>& bones, Vec2 direction, float phase, float run, float move)
	{
		// AD_HUMAN_V1 survivor palette and bind joints from H_Survivor.glb.
		constexpr int pelvis = 1;
		constexpr int leftThigh = 18;
		constexpr int rightThigh = 21;
		const float weight = move * (std::min)(1.0f, (1.0f - direction.y) * 3.4f);
		if (bones.size() != 24 || weight <= 0.001f) return;
		for (int thigh : { leftThigh, rightThigh })
		{
			const float side = thigh == leftThigh ? 1.0f : -1.0f;
			const float angle = phase * 6.2831853f;
			const float swing = side * std::sin(angle);
			const float lift = (std::max)(0.0f, side * std::cos(angle));
			const float reach = -direction.y * swing * (0.38f + 0.16f * run);
			// Step out then close the trailing foot without crossing the stance.
			const float roll = -0.23f * (side * std::abs(direction.x) + direction.x * swing);
			const float bend = 0.12f + lift * (0.36f + 0.20f * run);
			const SkinMatrix upper = PoseLegJoint(bones[pelvis], side * 0.095f, 0, 0.90f, reach - bend, roll);
			const SkinMatrix lower = PoseLegJoint(upper, side * 0.105f, 0, 0.48f, reach + bend, roll);
			const SkinMatrix foot = PoseLegJoint(lower, side * 0.105f, 0.005f, 0.105f, 0, 0);
			const SkinMatrix target[] = { upper, lower, foot };
			for (int joint = 0; joint < 3; ++joint)
			{
				SkinMatrix& pose = bones[thigh + joint];
				for (int k = 0; k < 16; ++k)
				{
					pose[k] += (target[joint][k] - pose[k]) * weight;
				}
			}
		}
	}
}

void Renderer::Person(const Character& actor, float r, float g, float b, Weapon weapon, const std::string& name,
	const std::string& routine, float alpha)
{
	ProfileLog::Get().Count("render.character_objects");
	const ResourcePack::Model* model = m_Resources.Find(name);
	if (!model)
	{
		return;
	}
	const bool player = m_BuiltGame && &actor == &m_BuiltGame->m_Player;
	PersonPose& state = m_PersonPoses[&actor];
	float dt = m_ResourceTime - state.m_Time;
	float dx = actor.m_Position.x - state.m_Position.x;
	float dy = actor.m_Position.y - state.m_Position.y;
	float distance = std::sqrt(dx * dx + dy * dy);
	bool reset = state.m_Time < 0 || dt < 0 || dt > 0.5f || distance > 20;
	if (reset)
	{
		state.m_StepDirection = Vec2(0, 1);
		state.m_MoveBlend = actor.m_Moving;
		state.m_RunBlend = 0;
		state.m_Phase = std::fmod(std::abs(actor.m_WalkPhase) / 6.2831853f, 1.0f);
	}
	else if (dt > 0)
	{
		float speed = distance / dt;
		float blend = (std::min)(1.0f, dt / 0.18f);
		state.m_MoveBlend += (actor.m_Moving - state.m_MoveBlend) * blend;
		float running = (std::max)(0.0f, (std::min)(1.0f, (speed - 4.5f) / 3.0f));
		state.m_RunBlend += (running - state.m_RunBlend) * blend;
		float cycleDistance = 2.25f + state.m_RunBlend * 2.0f;
		if (player && distance > 0.0001f)
		{
			// The mesh faces local -Y. Its +X side points left of the aim vector.
			const float across = (actor.m_Facing.x * dy - actor.m_Facing.y * dx) / distance;
			const float forward = (actor.m_Facing.x * dx + actor.m_Facing.y * dy) / distance;
			const float follow = 1.0f - std::exp(-dt / 0.06f);
			state.m_StepDirection.x += (across - state.m_StepDirection.x) * follow;
			state.m_StepDirection.y += (forward - state.m_StepDirection.y) * follow;
			cycleDistance *= 1.0f - 0.28f * std::abs(state.m_StepDirection.x);
		}
		state.m_Phase = std::fmod(state.m_Phase + distance / cycleDistance, 1.0f);
	}
	state.m_Time = m_ResourceTime;
	state.m_Position = actor.m_Position;
	std::vector<Matrix> bones;
	std::vector<Matrix> moving;
	std::vector<Matrix> running;
	Matrix hand;
	Matrix movingHand;
	Matrix runningHand;
	const bool firearm = IsFirearm(weapon);
	bool aiming = firearm && !actor.m_Surrender && (actor.m_Alert || name == "H_Survivor");
	std::string prefix = aiming ? "H_Aim" : "H_";
	std::string idle = aiming ? "H_AimIdle" : routine;
	if (idle == "H_CarryWalk")
	{
		idle = "H_Idle";
	}
	if (reset)
	{
		state.m_Routine = state.m_PreviousRoutine = idle;
	}
	if (state.m_Routine != idle)
	{
		state.m_PreviousRoutine = state.m_Routine;
		state.m_Routine = idle;
		state.m_RoutineBlend = 0;
	}
	state.m_RoutineBlend = (std::min)(1.0f, state.m_RoutineBlend + (reset ? 1.0f : (std::max)(0.0f, dt) / 0.18f));
	float idlePhase = std::fmod(m_ResourceTime * 0.5f + std::abs(actor.m_Home.x) * 0.037f, 1.0f);
	SampleResourcePose(*model, idle, idlePhase, bones, hand);
	SampleResourcePose(*model, !aiming && routine == "H_CarryWalk" ? "H_CarryWalk" : prefix + "Walk", state.m_Phase, moving, movingHand);
	SampleResourcePose(*model, prefix + "Run", state.m_Phase, running, runningHand);
	auto blendMatrix = [](Matrix& a, const Matrix& target, float amount)
	{
		for (int k = 0; k < 16; ++k)
		{
			a[k] += (target[k] - a[k]) * amount;
		}
	};
	if (state.m_RoutineBlend < 1)
	{
		std::vector<Matrix> previous;
		Matrix previousHand;
		SampleResourcePose(*model, state.m_PreviousRoutine, idlePhase, previous, previousHand);
		for (size_t i = 0; i < bones.size(); ++i)
		{
			blendMatrix(previous[i], bones[i], state.m_RoutineBlend);
		}
		blendMatrix(previousHand, hand, state.m_RoutineBlend);
		bones.swap(previous);
		hand = previousHand;
	}
	for (size_t i = 0; i < bones.size(); ++i)
	{
		blendMatrix(moving[i], running[i], state.m_RunBlend);
		blendMatrix(bones[i], moving[i], state.m_MoveBlend);
	}
	blendMatrix(movingHand, runningHand, state.m_RunBlend);
	blendMatrix(hand, movingHand, state.m_MoveBlend);
	if (actor.m_Surrender || actor.m_Health <= 0)
	{
		SampleResourcePose(*model, actor.m_Surrender ? "H_Surrender" : "H_TurnBase", 0, bones, hand);
	}
	else if (!firearm && actor.m_Cooldown > 0)
	{
		SampleResourcePose(*model, "H_Attack", (std::max)(0.0f, (std::min)(1.0f, 1 - actor.m_Cooldown / 0.65f)), bones, hand);
	}
	else if (player)
	{
		BlendDirectionalLegs(bones, state.m_StepDirection, state.m_Phase, state.m_RunBlend, state.m_MoveBlend);
	}
	const CharacterLights lights = LightsForCharacter(actor.m_Position);
	PushTransform();
	Translate(actor.m_Position.x, actor.m_Position.y, actor.m_Health > 0 ? 0.18f : 0.4f);
	Rotate(std::atan2(actor.m_Facing.y, actor.m_Facing.x) * 57.2957795f + 90, 0, 0, 1);
	if (actor.m_Health <= 0)
	{
		Rotate(90, 1, 0, 0);
	}
	Scale(1.65f, 1.65f, 1.65f);
	float hit = (std::min)(1.0f, actor.m_HitFlash / 0.2f);
	SubmitResource(*model, &bones, alpha, r * 1.6f, g * 1.6f, b * 1.6f, hit * hit, &lights);
	bool phone = routine == "H_PhoneCall" && actor.m_Moving < 0.5f && !actor.m_Alert;
	bool carry = routine == "H_CarryWalk" && !actor.m_Alert;
	if ((phone || carry) && actor.m_Health > 0 && !actor.m_Surrender)
	{
		const ResourcePack::Model* item = m_Resources.Find(phone ? "R_Handset" : "R_CarryBox");
		if (item)
		{
			SubmitResource(*item, &bones, alpha);
		}
	}
	if ((firearm || weapon == Weapon::Bat) && !phone && !carry && !actor.m_Surrender && actor.m_Health > 0)
	{
		const auto* held = m_Resources.Find(firearm ? "G_Pistol" : "G_Baton");
		if (held)
		{
			m_Transform = Multiply(m_Transform, hand);
			if (firearm)
			{
				const float sinceShot = GetWeaponInfo(weapon).m_Cooldown - actor.m_Cooldown;
				const float kick = actor.m_Cooldown > 0 ? (std::max)(0.0f, 1 - std::abs(sinceShot) / 0.12f) : 0;
				Translate(0, (weapon == Weapon::Shotgun ? 0.29f : 0.12f) * kick, 0);
				Rotate((weapon == Weapon::Shotgun ? -16.0f : -8.0f) * kick, 1, 0, 0);
			}
			const bool longGun = firearm && weapon != Weapon::Pistol;
			if (longGun)
			{
				// Fit packed metal and timber meshes around the animated grip in hand space.
				auto part = [&](const char* name, float y, float z, float width, float length, float height)
				{
					const auto* mesh = m_Resources.Find(name);
					if (!mesh) return;
					const auto& b = mesh->m_Bounds;
					PushTransform();
					Translate(0, y, z);
					Scale(width / (b[3] - b[0]), length / (b[4] - b[1]), height / (b[5] - b[2]));
					Translate(-(b[0] + b[3]) * 0.5f, -(b[1] + b[4]) * 0.5f, -(b[2] + b[5]) * 0.5f);
					SubmitResource(*mesh, nullptr, alpha);
					PopTransform();
				};
				const bool shotgun = weapon == Weapon::Shotgun;
				const bool compact = weapon == Weapon::Smg;
				part(shotgun ? "P_Crate_Wood" : "P_Locker", 0.20f, 0.05f, 0.16f, compact ? 0.25f : 0.52f, 0.21f);
				if (shotgun) part("P_Crate_Wood", -0.54f, 0.02f, 0.17f, 0.35f, 0.12f);
				else part("P_Locker", -0.19f, -0.10f, 0.12f, 0.15f, compact ? 0.30f : 0.36f);
				Scale(1.20f, shotgun ? 2.35f : compact ? 1.18f : 2.02f, 1);
			}
			SubmitResource(*held, nullptr, alpha);
		}
	}
	PopTransform();
}
