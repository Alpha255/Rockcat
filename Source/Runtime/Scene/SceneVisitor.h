#pragma once

#include "Scene/Scene.h"

struct DepthFirst {};
struct BreadthFirst {};

template<class Policy = DepthFirst>
class SceneVisitor
{
public:
	using EntityIterator = std::vector<Entity>::const_iterator;

	SceneVisitor(const Scene& InScene)
		: Scene(InScene)
		, Iterator(std::next(InScene.GetAllEntities().cbegin(), InScene.GetRoot().GetIndex()))
	{
	}

	EntityIterator Next() { return Next(Policy()); }
private:
	inline void MoveTo(const EntityID& Diff) { MoveTo(Diff.GetIndex()); }
	inline void MoveTo(const EntityID::IndexType Diff) { Iterator = std::next(Scene.GetAllEntities().cbegin(), Diff); }

	EntityIterator Next(DepthFirst)
	{
		if (Iterator->HasSibling())
		{
			Stack.push(Iterator->GetSibling().GetIndex());
		}

		if (Iterator->HasChild())
		{
			MoveTo(Iterator->GetChild());
		}
		else if (!Stack.empty())
		{
			MoveTo(Stack.top());
			Stack.pop();
		}
		else
		{
			Iterator = EntityIterator();
		}

		return Iterator;
	}

	EntityIterator Next(BreadthFirst)
	{
		if (Iterator->HasChild())
		{
			Stack.push(Iterator->GetChild().GetIndex());
		}

		if (Iterator->HasSibling())
		{
			MoveTo(Iterator->GetSibling());
		}
		else if (!Stack.empty())
		{
			MoveTo(Stack.top());
			Stack.pop();
		}
		else
		{
			Iterator = EntityIterator();
		}

		return Iterator;
	}

	const Scene& Scene;
	EntityIterator Iterator;
	std::stack<EntityID::IndexType> Stack;
};