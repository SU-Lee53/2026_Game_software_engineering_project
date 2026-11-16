#pragma once

#include "Actor.h"
#include <array>
#include <vector>

struct SceneView
{
	Vec2 m_Center;
	float m_Scale = 1;
	int m_Width = 1;
	int m_Height = 1;
	bool m_ScreenSpace = false;
};

struct SceneEntry
{
	const Actor* m_Actor = nullptr;
	Vec2 m_Position;
	float m_Elevation = 0;
	SceneRect m_Clip;
};

// Owns the render hierarchy. Entries are valid until the hierarchy is changed.
// No OpenGL dependency: the renderer supplies projection and consumes entries.
class SceneGraph
{
public:
	Actor& Root();
	void Clear();
	const std::vector<SceneEntry>& Collect(const SceneView& view);
	size_t VisitedCount() const;
	size_t PreparedCount() const;
	size_t CulledCount() const;
	size_t EarlyCulledCount() const;

private:
	struct PreparedNode
	{
		SceneEntry m_Entry;
		SceneRect m_Bounds;
		SceneRect m_SubtreeBounds;
		size_t m_End = 0;
	};
	SceneRect Project(const SceneRect& bounds, float low, float high, Vec2 position, float elevation) const;
	void Prepare(const Actor& actor, Vec2 parent, float elevation, SceneRect clip);
	Actor m_Root;
	SceneView m_View;
	std::vector<PreparedNode> m_Prepared;
	std::vector<SceneEntry> m_Entries;
	static const size_t PassCount = static_cast<size_t>(ScenePass::Overlay) + 1;
	std::array<std::vector<SceneEntry>, PassCount> m_Passes;
	size_t m_Visited = 0;
	size_t m_Culled = 0;
	size_t m_EarlyCulled = 0;
};
