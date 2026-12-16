#include "Scene/SceneGraph.h"

void Merge(SceneGraph& Dest, const SceneGraph& Src)
{
	if (Dest.IsEmpty())
	{
		Dest.SetRoot(*Src.GetRoot());
		Dest.Entities.insert(Dest.Entities.end(), Src.Entities.begin(), Src.Entities.end());
	}
	else
	{
		const auto Offset = Dest.GetNumEntity();
		auto Start = Dest.Entities.insert(Dest.Entities.end(), Src.Entities.begin(), Src.Entities.end());

		for (auto It = Start; It != Dest.Entities.end(); ++It)
		{
			Dest.SetEntityID(*It, EntityID(It->GetID() + Offset));
		}
	}
}

void Integrate(SceneGraph& Dest, SceneGraph& Src)
{
	if (Dest.IsEmpty())
	{
		Dest.SetRoot(*Src.GetRoot());
		Dest.Entities = std::move(Src.Entities);
	}
	else
	{
		const auto Offset = Dest.GetNumEntity();
		for (auto& Node : Src.GetAllEntities())
		{
			Src.SetEntityID(Node, EntityID(Node.GetID() + Offset));
		}

		Dest.Entities.insert(Dest.Entities.end(), Src.Entities.begin(), Src.Entities.end());
	}
}
