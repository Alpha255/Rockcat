#pragma once

#include "Core/Math/Vector4.h"

NAMESPACE_START(Math)

class AABB
{
public:
	AABB()
		: Min(0.0f, 0.0f, 0.0f)
		, Max(1.0f, 1.0f, 1.0f)
	{
	}

	AABB(const Vector3& Min, const Vector3& Max)
		: Min(Min)
		, Max(Max)
	{
	}

	inline Vector3 GetMin() const { return Min; }
	inline Vector3 GetMax() const { return Max; }
	inline Vector3 GetCenter() const { return (Max + Min) * 0.5f; }
	inline Vector3 GetExtents() const { return (Max - Min) * 0.5f; }

	inline static AABB CreateFromVertices(const Vector3* Data, uint32_t Count)
	{
		std::vector<Vector3> Vertices(Count);
		VERIFY(memcpy_s(Vertices.data(), sizeof(Vector3) * Count, Data, sizeof(Vector3) * Count) == 0);
		return CreateFromVertices(Vertices);
	}
	static AABB CreateFromVertices(const std::vector<Vector3>& Vertices);

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(Min),
			CEREAL_NVP(Max)
		);
	}
protected:
private:
	Vector3 Min;
	Vector3 Max;
};

NAMESPACE_END(Math)
