#pragma once

#include "Core/Math/Transform.h"
#include "Scene/Components/ComponentBase.h"

class TransformComponent : public ComponentBase
{
public:
	REGISTER_COMPONENT(TransformComponent, ComponentBase);

	using ComponentBase::ComponentBase;

	inline TransformComponent& SetTranslation(const Math::Vector3& Translation)
	{
		Transform.SetTranslation(Translation);
		return *this;
	}

	inline TransformComponent& SetTranslation(const float X, const float Y, const float Z)
	{
		Transform.SetTranslation(X, Y, Z);
		return *this;
	}

	inline TransformComponent& SetTranslationX(const float X)
	{
		Transform.SetTranslationX(X);
		return *this;
	}

	inline TransformComponent& SetTranslationY(const float Y)
	{
		Transform.SetTranslationY(Y);
		return *this;
	}

	inline TransformComponent& SetTranslationZ(const float Z)
	{
		Transform.SetTranslationZ(Z);
		return *this;
	}

	inline TransformComponent& SetRotationX(const float Angle)
	{
		Transform.SetRotationXAxis(Angle);
		return *this;
	}

	inline TransformComponent& SetRotationY(const float Angle)
	{
		Transform.SetRotationYAxis(Angle);
		return *this;
	}

	inline TransformComponent& SetRotationZ(const float Angle)
	{
		Transform.SetRotationZAxis(Angle);
		return *this;
	}

	inline TransformComponent& SetRotation(const Math::Vector3& Rotation)
	{
		Transform.SetRotation(Rotation);
		return *this;
	}

	inline TransformComponent& SetRotation(const Math::Quaternion& Rotation)
	{
		Transform.SetRotation(Rotation);
		return *this;
	}

	inline TransformComponent& SetRotation(const float X, const float Y, const float Z, const float W)
	{
		Transform.SetRotation(X, Y, Z, W);
		return *this;
	}

	inline TransformComponent& SetRotation(const float X, const float Y, const float Z)
	{
		Transform.SetRotation(X, Y, Z);
		return *this;
	}

	inline TransformComponent& SetRotationAxis(const Math::Vector3& Axis, const float Angle)
	{
		Transform.SetRotationAxis(Axis, Angle);
		return *this;
	}

	inline TransformComponent& SetScale(const Math::Vector3& Scalling)
	{
		Transform.SetScale(Scalling);
		return *this;
	}

	inline TransformComponent& SetScale(const float X, const float Y, const float Z)
	{
		Transform.SetScale(X, Y, Z);
		return *this;
	}

	inline TransformComponent& SetScale(const float Scalling)
	{
		Transform.SetScale(Scalling);
		return *this;
	}

	inline void SetTransform(const Math::Transform& InTransform) { Transform = InTransform; }

	inline Math::Vector3 GetTranslation() const { return Transform.GetTranslation(); }
	inline Math::Vector3 GetScalling() const { return Transform.GetScalling(); }
	inline Math::Quaternion GetRotation() const { return Transform.GetRotation(); }
	inline void Reset() { Transform.Identity(); }

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(Transform)
		);
	}
private:
	Math::Transform Transform;
};

CEREAL_REGISTER_TYPE(TransformComponent);
CEREAL_REGISTER_POLYMORPHIC_RELATION(ComponentBase, TransformComponent);