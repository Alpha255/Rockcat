#pragma once

#include "Core/Math/AABB.h"
#include "Core/Math/Sphere.h"

class BoxSphereBounds
{
public:
	BoxSphereBounds() = default;
	BoxSphereBounds(const Math::Vector3& Origin, const Math::Vector3& Extents, const float Radius)
		: Origin(Origin)
		, Extents(Extents)
		, SphereRadius(Radius)
	{
	}
	
	inline const Math::Vector3& GetOrigin() const { return Origin; }
	inline const Math::Vector3& GetExtents() const { return Extents; }
	inline Math::AABB GetAABB() const { return Math::AABB(Origin - Extents, Origin + Extents); }
	inline Math::Sphere GetSphere() const { return Math::Sphere(Origin, SphereRadius); }

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(Origin),
			CEREAL_NVP(Extents),
			CEREAL_NVP(SphereRadius)
		);
	}
private:
	Math::Vector3 Origin;
	Math::Vector3 Extents;

	float SphereRadius = 0.0f;
};
