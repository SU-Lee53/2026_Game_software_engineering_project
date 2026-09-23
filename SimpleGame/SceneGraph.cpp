#include "stdafx.h"
#include "SceneGraph.h"
#include <algorithm>
#include <cmath>
#include <limits>

Actor& SceneGraph::Root()
{
	return m_Root;
}

void SceneGraph::Clear()
{
	m_Root = Actor();
	m_Entries.clear();
	m_Prepared.clear();
}

SceneRect SceneGraph::Project(const SceneRect& bounds, float low, float high, Vec2 position, float elevation) const
{
	if (bounds.Empty())
	{
		return SceneRect();
	}
	float limit = (std::numeric_limits<float>::max)();
	SceneRect result(limit, limit, -limit, -limit);
	for (int corner = 0; corner < 8; ++corner)
	{
		float x = position.x + ((corner & 1) ? bounds.m_Right : bounds.m_Left);
		float y = position.y + ((corner & 2) ? bounds.m_Top : bounds.m_Bottom);
		float z = elevation + ((corner & 4) ? high : low);
		float sx = x;
		float sy = float(m_View.m_Height) - y;
		if (!m_View.m_ScreenSpace)
		{
			x -= m_View.m_Center.x;
			y -= m_View.m_Center.y;
			sx = m_View.m_Width * 0.5f + (x - y) * 0.70710678f * m_View.m_Scale;
			sy = m_View.m_Height * 0.5f + ((x + y) * 0.70710678f * std::cos(57.5f * 0.01745329252f)
				+ z * std::sin(57.5f * 0.01745329252f)) * m_View.m_Scale;
		}
		result.m_Left = (std::min)(result.m_Left, sx);
		result.m_Right = (std::max)(result.m_Right, sx);
		result.m_Bottom = (std::min)(result.m_Bottom, sy);
		result.m_Top = (std::max)(result.m_Top, sy);
	}
	return result;
}

void SceneGraph::Prepare(const Actor& actor, Vec2 parent, float elevation, SceneRect clip)
{
	if (!actor.m_Visible || clip.Empty())
	{
		return;
	}
	Vec2 position(parent.x + actor.m_Position.x, parent.y + actor.m_Position.y);
	elevation += actor.m_Elevation;
	size_t index = m_Prepared.size();
	PreparedNode node;
	node.m_Entry.m_Actor = &actor;
	node.m_Entry.m_Position = position;
	node.m_Entry.m_Elevation = elevation;
	node.m_Entry.m_Clip = clip;
	if (actor.m_Draw)
	{
		node.m_Bounds = Project(actor.m_Bounds, actor.m_MinHeight, actor.m_MaxHeight, position, elevation).Intersect(clip);
		node.m_SubtreeBounds = node.m_Bounds;
	}
	m_Prepared.push_back(node);
	if (actor.m_ClipChildren)
	{
		clip = clip.Intersect(Project(actor.m_Clip, 0, 0, position, elevation));
	}
	for (const auto& child : actor.Children())
	{
		size_t childIndex = m_Prepared.size();
		Prepare(*child, position, elevation, clip);
		if (m_Prepared.size() > childIndex)
		{
			m_Prepared[index].m_SubtreeBounds.Include(m_Prepared[childIndex].m_SubtreeBounds);
		}
	}
	m_Prepared[index].m_End = m_Prepared.size();
}

const std::vector<SceneEntry>& SceneGraph::Collect(const SceneView& view)
{
	m_View = view;
	m_Prepared.clear();
	m_Entries.clear();
	m_Visited = 0;
	m_Culled = 0;
	Prepare(m_Root, Vec2(), 0, SceneRect(0, 0, float(view.m_Width), float(view.m_Height)));
	for (size_t i = 0; i < m_Prepared.size();)
	{
		const PreparedNode& node = m_Prepared[i];
		++m_Visited;
		if (node.m_SubtreeBounds.Empty())
		{
			m_Culled += node.m_End - i;
			i = node.m_End;
			continue;
		}
		if (node.m_Entry.m_Actor->m_Draw && !node.m_Bounds.Empty())
		{
			m_Entries.push_back(node.m_Entry);
		}
		++i;
	}
	std::stable_sort(m_Entries.begin(), m_Entries.end(), [](const SceneEntry& a, const SceneEntry& b)
	{
		if (a.m_Actor->m_Pass != b.m_Actor->m_Pass)
		{
			return a.m_Actor->m_Pass < b.m_Actor->m_Pass;
		}
		if (a.m_Actor->m_Pass == ScenePass::Transparent)
		{
			// Camera depth includes elevation as well as the ground-plane position.
			float first = (a.m_Position.x + a.m_Position.y) * -0.5963678f + a.m_Elevation * 0.5372996f;
			float second = (b.m_Position.x + b.m_Position.y) * -0.5963678f + b.m_Elevation * 0.5372996f;
			return first < second;
		}
		return false;
	});
	return m_Entries;
}

size_t SceneGraph::VisitedCount() const
{
	return m_Visited;
}

size_t SceneGraph::CulledCount() const
{
	return m_Culled;
}
