#pragma once

#include "Core/ObjectID.h"
#include "Scene/Components/ComponentBase.h"

using EntityID = ObjectID<class Entity>;

class Entity
{
public:
	Entity() = default;

	Entity(Name&& InName, EntityID ID, EntityID Parent = EntityID())
		: ID(ID)
		, Parent(Parent)
		, EntityName(std::move(InName))
	{
	}

	Entity(const Entity&) = default;
	Entity(Entity&&) = default;
	Entity& operator=(const Entity&) = default;

	inline bool IsValid() const { return ID.IsValid(); }

	inline EntityID GetID() const { return ID; }

	inline bool HasParent() const { return Parent.IsValid(); }
	inline EntityID GetParent() const { return Parent; }
	inline Entity& SetParent(EntityID ParentID) { Parent = ParentID; return *this; }
	inline Entity& SetParent(const Entity& InParent) { this->Parent = InParent.GetID(); return *this; }

	inline bool HasChild() const { return Child.IsValid(); }
	inline EntityID GetChild() const { return Child; }
	inline Entity& SetChild(EntityID ChildID) { Child = ChildID; return *this; }
	inline Entity& SetChild(const Entity& InChild) { this->Child = InChild.GetID(); return *this; }

	inline bool HasSibling() const { return Sibling.IsValid(); }
	inline EntityID GetSibling() const { return Sibling; }
	inline Entity& SetSibling(EntityID SiblingID) { Sibling = SiblingID; return *this; }
	inline Entity& SetSibling(const Entity& InSibling) { this->Sibling = InSibling.GetID(); return *this; }

	inline bool IsVisible() const { return Visible; }
	inline Entity& SetVisible(bool InVisible) { this->Visible = InVisible; return *this; }

	inline bool IsSelected() const { return Selected; }
	inline Entity& SetSelected(bool InSelected) { this->Selected = InSelected; return *this; }

	inline const Name& GetName() const { return EntityName; }
	inline Entity& SetName(Name&& InName) { EntityName = std::move(InName); return *this; }

	inline bool IsAlive() const { return Alive; }

	template<class T>
	bool HasComponent()
	{
		for (auto Comp : Components)
		{
			if (Comp && Comp->IsA<T>())
			{
				return true;
			}
		}

		return false;
	}

	template<class T>
	std::shared_ptr<T> GetComponent()
	{
		for (auto Comp : Components)
		{
			if (Comp && Comp->IsA<T>())
			{
				return Cast<T>(Comp);
			}
		}

		return nullptr;
	}

	template<class T>
	std::vector<std::shared_ptr<T>> GetComponents()
	{
		std::vector<std::shared_ptr<T>> FoundComponents;
		for (auto Comp : this->Components)
		{
			if (Comp && Comp->IsA<T>())
			{
				FoundComponents.push_back(Cast<T>(Comp));
			}
		}

		return FoundComponents;
	}

	template<class T, class... Args>
	inline std::shared_ptr<T> AddComponent(Args&&... InArgs)
	{
		return Cast<T>(Components.emplace_back(ComponentPool::Get().Allocate<T>(this, std::forward<Args>(InArgs)...)));
	}

	template<class T>
	void RemoveComponent()
	{
		for (auto It = Components.begin(); It != Components.end(); ++It)
		{
			if (Cast<T>((*It))->template IsA<T>())
			{
				Components.erase(It);
				break;
			}
		}
	}

	template<class T>
	void RemoveComponents()
	{
		for (auto It = Components.begin(); It != Components.end(); ++It)
		{
			if (Cast<T>((*It))->template IsA<T>())
			{
				It = Components.erase(It);
			}
		}
	}

	void RemoveAllComponents()
	{
		Components.clear();
	}

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(ID),
			CEREAL_NVP(Parent),
			CEREAL_NVP(Child),
			CEREAL_NVP(Sibling),
			CEREAL_NVP(Visible),
			CEREAL_NVP(Selected),
			CEREAL_NVP(EntityName),
			CEREAL_NVP(Components)
		);
	}
protected:
	friend class SceneGraph;
	friend class Scene;

	inline void SetID(EntityID InID) { this->ID = std::move(InID); }
	
	inline Entity& SetAlive(bool InAlive) { this->Alive = InAlive; return *this; }

	inline const std::vector<std::shared_ptr<ComponentBase>>& GetAllComponents() const { return Components; }
private:
	EntityID ID;
	EntityID Parent;
	EntityID Child;
	EntityID Sibling;

	bool Alive = true;
	bool Visible = true;
	bool Selected = false;

	Name EntityName;

	std::vector<std::shared_ptr<ComponentBase>> Components;
};

class SceneGraph
{
public:
	inline Entity& AddSibling(Entity& Sibling, Name&& InName)
	{
		assert(Sibling.IsValid() && Sibling.GetID().GetIndex() < Entities.size());

		auto NextSibing = &Sibling;
		while (NextSibing->HasSibling())
		{
			NextSibing = GetEntity(NextSibing->GetSibling());
		}

		Entity& Node = AddEntity(NextSibing->GetParent(), std::move(InName));
		NextSibing->SetSibling(Node);
		return Node;
	}

	inline Entity& AddSibling(EntityID SiblingID, Name&& InName)
	{
		return AddSibling(*GetEntity(SiblingID), std::move(InName));
	}

	inline Entity& AddChild(Entity& Parent, Name&& InName)
	{
		assert(Parent.IsValid() && Parent.GetID().GetIndex() < Entities.size());

		if (Parent.HasChild())
		{
			return AddSibling(Parent.GetChild(), std::move(InName));
		}

		Entity& Node = AddEntity(Parent.GetID(), std::move(InName));
		Parent.SetChild(Node.GetID());
		return Node;
	}

	inline Entity& AddChild(EntityID ParentID, Name&& InName)
	{
		return AddChild(*GetEntity(ParentID), std::move(InName));
	}

	inline Entity& AddEntity(EntityID Parent, Name&& InName)
	{
		EntityID ID = EntityID(static_cast<EntityID::IndexType>(Entities.size()));
		return Entities.emplace_back(Entity(std::move(InName), ID, Parent));
	}

	void RemoveEntity(EntityID ID)
	{
		if (ID.IsValid() && ID.GetIndex() < Entities.size())
		{
			Entities[ID.GetIndex()].SetAlive(false)
				.RemoveAllComponents();
		}
	}

	void RemoveInvalidEntities()
	{
		std::vector<Entity> AliveEntities;
		AliveEntities.reserve(Entities.size());
		for (auto It = Entities.begin(); It != Entities.end(); ++It)
		{
			if (It->IsAlive())
			{
				AliveEntities.emplace_back(std::move(*It));
			}
		}
		std::swap(Entities, AliveEntities);
	}

	const Entity* GetEntity(Name&& InName) const
	{
		for (auto& Entity : Entities)
		{
			if (Entity.IsAlive() && Entity.GetName() == InName)
			{
				return &Entity;
			}
		}
		return nullptr;
	}

	inline Entity* GetEntity(Name&& InName)
	{
		for (auto& Entity : Entities)
		{
			if (Entity.IsAlive() && Entity.GetName() == InName)
			{
				return &Entity;
			}
		}
		return nullptr;
	}

	inline const Entity* GetEntity(const EntityID& ID) const
	{
		assert(ID.IsValid() && ID.GetIndex() < Entities.size());
		return Entities[ID.GetIndex()].IsAlive() ? &Entities[ID.GetIndex()] : nullptr;
	}

	inline Entity* GetEntity(const EntityID& ID)
	{
		assert(ID.IsValid() && ID.GetIndex() < Entities.size());
		return Entities[ID.GetIndex()].IsAlive() ? &Entities[ID.GetIndex()] : nullptr;
	}

	inline const Entity* GetRoot() const { return Root.IsValid() ? GetEntity(Root) : nullptr; }
	inline Entity* GetRoot() { return Root.IsValid() ? GetEntity(Root) : nullptr; }
	inline const std::vector<Entity>& GetAllEntities() const { return Entities; }
	inline uint32_t GetNumEntity() const { return static_cast<uint32_t>(Entities.size()); }
	inline bool IsEmpty() const { return Entities.empty(); }

	template<class T, class ...Args>
	std::shared_ptr<T> AddComponent(EntityID Owner, Args&&... ConstructArgs)
	{

	}

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(Root),
			CEREAL_NVP(Entities)
		);
	}

protected:
	friend class AssimpSceneLoader;

	inline void SetRoot(EntityID ID) { Root = ID; }

	inline void SetRoot(const Entity& Node) { return SetRoot(Node.GetID()); }

	inline void SetEntityID(Entity& Node, EntityID ID) { Node.SetID(ID); }

	inline std::vector<Entity>& GetAllEntities() { return Entities; }

	friend void Merge(SceneGraph& Dest, const SceneGraph& Src);
	friend void Integrate(SceneGraph& Dest, SceneGraph& Src);
private:
	EntityID Root;
	std::vector<Entity> Entities;
};
