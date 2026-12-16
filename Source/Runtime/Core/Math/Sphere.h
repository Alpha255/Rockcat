#pragma once

#include "Core/Math/Vector4.h"

NAMESPACE_START(Math)

class Sphere
{
public:
	Sphere() = default;

	Sphere(const Vector3& Center, float Radius)
		: Center(Center)
		, Radius(Radius)
	{
	}

	const Vector3& GetCenter() const { return Center; }
	float GetRadius() const { return Radius; }
protected:
private:
	Vector3 Center;
	float Radius;
};

NAMESPACE_END(Math)
