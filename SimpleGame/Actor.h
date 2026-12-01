#pragma once

#include <memory>
#include <vector>
#include <functional>
#include <string>
#include <utility>

struct Vec2
{
	float x = 0;
	float y = 0;
	constexpr Vec2() = default;
	constexpr Vec2(float px, float py) : x(px), y(py) {}
};

// Rectangle coordinates are left/bottom/right/top in the selected scene space.
struct SceneRect
{
	float m_Left = 0;
	float m_Bottom = 0;
	float m_Right = 0;
	float m_Top = 0;
	SceneRect() = default;
	SceneRect(float left, float bottom, float right, float top)
		: m_Left(left), m_Bottom(bottom), m_Right(right), m_Top(top) {}
	bool Empty() const;
	SceneRect Intersect(const SceneRect& other) const;
	void Include(const SceneRect& other);
};

enum class ScenePass { Terrain, Shadow, Opaque, Transparent, Effect, Overlay };

// Draw callbacks use local coordinates. Position, visibility and clipping are
// inherited by descendants. Geometry inside one actor is a single drawable.
class Actor
{
public:
	Actor() = default;
	virtual ~Actor() = default;
	Actor(const Actor& other);
	Actor& operator=(const Actor& other);
	Actor(Actor&& other) noexcept = default;
	Actor& operator=(Actor&& other) noexcept = default;
	Actor& AddChild(Actor child);
	bool RemoveChild(const Actor& child);
	void ClearChildren();
	const std::vector<std::unique_ptr<Actor>>& Children() const;

	Vec2 m_Position;
	float m_Elevation = 0;
	std::string m_Name;
	bool m_Visible = true;
	SceneRect m_Bounds;
	float m_MinHeight = 0;
	float m_MaxHeight = 0;
	// Local XY rectangle; projected to an axis-aligned screen scissor.
	bool m_ClipChildren = false;
	SceneRect m_Clip;
	// The bounds must contain descendants when early subtree culling is enabled.
	bool m_CullChildren = false;
	ScenePass m_Pass = ScenePass::Opaque;
	std::function<void()> m_Draw;

private:
	std::vector<std::unique_ptr<Actor>> m_Children;
};
