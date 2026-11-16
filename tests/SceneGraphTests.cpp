#include "../SimpleGame/SceneGraph.h"
#include <stdexcept>
#include <iostream>

namespace
{
	void Require(bool condition)
	{
		if (!condition)
		{
			throw std::runtime_error("Scene graph behavior check failed");
		}
	}

	Actor Drawable(Vec2 position = Vec2())
	{
		Actor actor;
		actor.m_Position = position;
		actor.m_Bounds = SceneRect(0, 0, 10, 10);
		actor.m_Draw = []() {};
		return actor;
	}

	SceneView ScreenView()
	{
		SceneView view;
		view.m_Width = 100;
		view.m_Height = 100;
		view.m_ScreenSpace = true;
		return view;
	}

	void SceneGraphInheritsPositionAndVisibility()
	{
		SceneGraph scene;
		Actor& parent = scene.Root().AddChild(Actor());
		parent.m_Position = Vec2(20, 30);
		parent.m_Elevation = 2;
		parent.AddChild(Drawable(Vec2(3, 4))).m_Elevation = 5;
		const auto& entries = scene.Collect(ScreenView());
		Require(entries.size() == 1);
		Require(entries[0].m_Position.x == 23 && entries[0].m_Position.y == 34);
		Require(entries[0].m_Elevation == 7);
		parent.m_Visible = false;
		Require(scene.Collect(ScreenView()).empty());
	}

	void SceneGraphIntersectsNestedClips()
	{
		SceneGraph scene;
		Actor& parent = scene.Root().AddChild(Actor());
		parent.m_Position = Vec2(10, 10);
		parent.m_ClipChildren = true;
		parent.m_Clip = SceneRect(0, 0, 40, 40);
		Actor& child = parent.AddChild(Actor());
		child.m_Position = Vec2(20, 20);
		child.m_ClipChildren = true;
		child.m_Clip = SceneRect(0, 0, 40, 40);
		child.AddChild(Drawable());
		const auto& entries = scene.Collect(ScreenView());
		Require(entries.size() == 1);
		Require(entries[0].m_Clip.m_Left == 30 && entries[0].m_Clip.m_Right == 50);
		Require(entries[0].m_Clip.m_Bottom == 50 && entries[0].m_Clip.m_Top == 70);
		child.m_Position = Vec2(60, 60);
		Require(scene.Collect(ScreenView()).empty());
	}

	void SceneGraphIncludesChildrenOutsideParentBounds()
	{
		SceneGraph scene;
		Actor& parent = scene.Root().AddChild(Drawable(Vec2(200, 200)));
		parent.AddChild(Drawable(Vec2(-180, -180)));
		Require(scene.Collect(ScreenView()).size() == 1);
		parent.ClearChildren();
		Require(scene.Collect(ScreenView()).empty());
		Require(scene.CulledCount() == 2);
	}

	void SceneGraphSortsTransparentActorsAcrossBranches()
	{
		SceneGraph scene;
		Actor& nearGroup = scene.Root().AddChild(Actor());
		Actor& nearActor = nearGroup.AddChild(Drawable(Vec2(10, 10)));
		nearActor.m_Name = "near";
		nearActor.m_Pass = ScenePass::Transparent;
		Actor& farGroup = scene.Root().AddChild(Actor());
		Actor& farActor = farGroup.AddChild(Drawable(Vec2(40, 40)));
		farActor.m_Name = "far";
		farActor.m_Pass = ScenePass::Transparent;
		scene.Root().AddChild(Drawable()).m_Pass = ScenePass::Opaque;
		SceneView view = ScreenView();
		view.m_ScreenSpace = false;
		const auto& entries = scene.Collect(view);
		Require(entries.size() == 3);
		Require(entries[0].m_Actor->m_Pass == ScenePass::Opaque);
		Require(entries[1].m_Actor->m_Name == "far");
		Require(entries[2].m_Actor->m_Name == "near");
	}

	void SceneGraphUsesHeightWhenCulling()
	{
		SceneGraph scene;
		Actor& tall = scene.Root().AddChild(Drawable(Vec2(-100, -100)));
		SceneView view = ScreenView();
		view.m_ScreenSpace = false;
		Require(scene.Collect(view).empty());
		tall.m_MaxHeight = 100;
		Require(scene.Collect(view).size() == 1);
	}

	void SceneGraphSkipsOffscreenGroupsBeforePreparingChildren()
	{
		SceneGraph scene;
		Actor group;
		group.m_CullChildren = true;
		group.m_Bounds = SceneRect(200, 200, 220, 220);
		Actor& stored = scene.Root().AddChild(group);
		stored.AddChild(Drawable(Vec2(10, 10)));
		Require(scene.Collect(ScreenView()).empty());
		Require(scene.EarlyCulledCount() == 1);
		Require(scene.PreparedCount() == 1);
		stored.m_Bounds = SceneRect(0, 0, 30, 30);
		Require(scene.Collect(ScreenView()).size() == 1);
	}

	void ActorCopiesAndRemovesOwnedChildren()
	{
		Actor original;
		Actor& child = original.AddChild(Drawable());
		Actor copy = original;
		child.m_Position.x = 50;
		Require(copy.Children()[0]->m_Position.x == 0);
		for (int i = 0; i < 100; ++i)
		{
			original.AddChild(Actor());
		}
		Require(original.RemoveChild(child));
		Require(original.Children().size() == 100);
		Require(copy.Children().size() == 1);
	}
}

int main()
{
	SceneGraphInheritsPositionAndVisibility();
	SceneGraphIntersectsNestedClips();
	SceneGraphIncludesChildrenOutsideParentBounds();
	SceneGraphSortsTransparentActorsAcrossBranches();
	SceneGraphUsesHeightWhenCulling();
	SceneGraphSkipsOffscreenGroupsBeforePreparingChildren();
	ActorCopiesAndRemovesOwnedChildren();
	std::cout << "7 scene graph behavior checks passed.\n";
}
