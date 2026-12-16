#pragma once

#include "Scene/Components/ComponentBase.h"
#include "Scene/BoxSphereBounds.h"

///  PrimitiveBuffers ???
class PrimitiveComponent : public ComponentBase
{
public:
	REGISTER_COMPONENT(PrimitiveComponent, ComponentBase);

	using ComponentBase::ComponentBase;

	inline const BoxSphereBounds& GetBounds() const { return Bounds; }
	inline void SetBounds(const BoxSphereBounds& InBounds) { this->Bounds = InBounds; }

	inline const BoxSphereBounds& GetLocalBounds() const { return LocalBounds; }
	inline void SetLocalBounds(const BoxSphereBounds& InBounds) { LocalBounds = InBounds; }

	inline bool IsCastShadow() const { return CastShadow; }
	inline void SetCastShadow(bool InCastShadow) { this->CastShadow = InCastShadow; }

	inline const Name& GetName() const { return ComponentName; }
	inline void SetName(Name&& InName) { ComponentName = std::move(InName); }

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_BASE(ComponentBase),
			CEREAL_NVP(Bounds),
			CEREAL_NVP(LocalBounds),
			CEREAL_NVP(CastShadow),
			CEREAL_NVP(ComponentName)
		);
	}
private:
	BoxSphereBounds Bounds;
	BoxSphereBounds LocalBounds;

	bool CastShadow = true;

	Name ComponentName;
};
