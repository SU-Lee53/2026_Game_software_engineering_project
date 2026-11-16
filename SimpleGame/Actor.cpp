#include "stdafx.h"
#include "Actor.h"
#include <algorithm>

bool SceneRect::Empty() const
{
	return m_Right <= m_Left || m_Top <= m_Bottom;
}

SceneRect SceneRect::Intersect(const SceneRect& other) const
{
	return SceneRect((std::max)(m_Left, other.m_Left), (std::max)(m_Bottom, other.m_Bottom),
		(std::min)(m_Right, other.m_Right), (std::min)(m_Top, other.m_Top));
}

void SceneRect::Include(const SceneRect& other)
{
	if (other.Empty())
	{
		return;
	}
	if (Empty())
	{
		*this = other;
		return;
	}
	m_Left = (std::min)(m_Left, other.m_Left);
	m_Bottom = (std::min)(m_Bottom, other.m_Bottom);
	m_Right = (std::max)(m_Right, other.m_Right);
	m_Top = (std::max)(m_Top, other.m_Top);
}

Actor& Actor::AddChild(Actor child)
{
	m_Children.push_back(std::make_unique<Actor>(std::move(child)));
	return *m_Children.back();
}

void Actor::ClearChildren()
{
	m_Children.clear();
}

const std::vector<std::unique_ptr<Actor>>& Actor::Children() const
{
	return m_Children;
}

bool Actor::RemoveChild(const Actor& child)
{
	for (auto item = m_Children.begin(); item != m_Children.end(); ++item)
	{
		if (item->get() == &child)
		{
			m_Children.erase(item);
			return true;
		}
	}
	return false;
}

Actor::Actor(const Actor& other)
	: m_Position(other.m_Position), m_Elevation(other.m_Elevation), m_Name(other.m_Name),
	m_Visible(other.m_Visible), m_Bounds(other.m_Bounds), m_MinHeight(other.m_MinHeight),
	m_MaxHeight(other.m_MaxHeight), m_ClipChildren(other.m_ClipChildren),
	m_Clip(other.m_Clip), m_CullChildren(other.m_CullChildren),
	m_Pass(other.m_Pass), m_Draw(other.m_Draw)
{
	for (const auto& child : other.m_Children)
	{
		AddChild(*child);
	}
}

Actor& Actor::operator=(const Actor& other)
{
	if (this != &other)
	{
		Actor copy(other);
		*this = std::move(copy);
	}
	return *this;
}
