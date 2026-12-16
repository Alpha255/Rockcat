#pragma once

#include "Core/Singleton.h"
#include "Core/Cereal.h"
#include "Core/Name.h"

#include <type_traits>

using ComponentID = uint64_t;

#define REGISTER_COMPONENT(ComponentType, BaseType) \
public: \
	constexpr static ComponentID ID = FnvHash(#ComponentType); \
protected: \
	bool Is(ComponentID CompID) const override { return ID == CompID || BaseType::Is(CompID); } \
public:

class ComponentBase : public std::enable_shared_from_this<ComponentBase>
{
public:
	constexpr static ComponentID ID = FnvHash("ComponentBase");

	ComponentBase() = default;

	ComponentBase(class Entity* Owner)
		: Owner(Owner)
	{
	}

	virtual ~ComponentBase() = default;

	inline const class Entity* GetOwner() const { return Owner; }

	inline bool IsTickable() const { return Tickable; }
	inline void SetTickable(bool InTickable) { this->Tickable = InTickable; }

	virtual void Tick(float /*ElapsedSeconds*/) {}

	virtual void ApplyOverrideProperties(const ComponentBase&) {}

	template<class T>
	inline bool IsA() const
	{
		static_assert(std::is_base_of_v<ComponentBase, T>, "T must be derived from ComponentBase");
		return Is(T::ID);
	}

	template<class Archive>
	void serialize(Archive&)
	{
	}
protected:
	virtual bool Is(ComponentID CompID) const { return ID == CompID; }
private:
	inline void SetOwner(class Entity* InOwner) { this->Owner = InOwner; }
	
	class Entity* Owner = nullptr;
	bool Tickable = false;
};

class ComponentPool : public Singleton<ComponentPool>
{
public:
	template<class T, class... Args>
	std::shared_ptr<T> Allocate(Args&&... InArgs)
	{
		static_assert(std::is_base_of_v<ComponentBase, T>, "T must be derived from ComponentBase");

		auto& FreeList = this->FreeComponents[T::ID];
		if (FreeList.empty())
		{
			return std::make_shared<T>(std::forward<Args>(InArgs)...);
		}
		else
		{
			auto Component = Cast<T>(FreeList.front());
			FreeList.pop_front();
			new (Component.get()) T(std::forward<Args>(InArgs)...);
			return Component;
		}
	}

	template<class T>
	void Free(std::shared_ptr<T>& Component)
	{
		if (Component)
		{
			FreeComponents[T::ID].emplace_back(std::move(Component));
		}
	}
private:
	std::unordered_map<ComponentID, std::list<std::shared_ptr<ComponentBase>>> FreeComponents;
};

CEREAL_REGISTER_TYPE(ComponentBase);
