#pragma once

#include "Core/Math/Matrix.h"
#include "Core/Math/Euler.h"
#include "Core/Math/Quaternion.h"

NAMESPACE_START(Math)

class Transform
{
public:
	Transform()
	{
		Identity();
	}

	Transform(const Vector3& InTranslation, const Vector3& InScalling, const Quaternion& InRotation)
		: Translation(InTranslation)
		, Scalling(InScalling)
		, Rotation(InRotation)
	{
	}

	inline void Identity()
	{
		Scalling = Vector3(1.0f);
		Translation = Vector3(0.0f);
		Rotation = Quaternion();
	}

	inline Transform& SetTranslation(const Vector3& InTranslation)
	{
		this->Translation = InTranslation;
		return *this;
	}

	inline Transform& SetTranslation(const float X, const float Y, const float Z)
	{
		Translation = Vector3(X, Y, Z);
		return *this;
	}

	inline Transform& SetTranslationX(const float X)
	{
		Translation.x = X;
		return *this;
	}

	inline Transform& SetTranslationY(const float Y)
	{
		Translation.y = Y;
		return *this;
	}

	inline Transform& SetTranslationZ(const float Z)
	{
		Translation.x = Z;
		return *this;
	}

	inline Vector3 GetTranslation() const { return Translation; }

	inline Transform& SetScale(const Vector3& InScalling)
	{
		this->Scalling = InScalling;
		return *this;
	}

	inline Transform& SetScale(const float X, const float Y, const float Z)
	{
		Scalling = Vector3(X, Y, Z);
		return *this;
	}

	inline Transform& SetScale(const float InScalling)
	{
		this->Scalling = Vector3(InScalling);
		return *this;
	}

	inline Vector3 GetScalling() const { return Scalling; }

	inline Transform& SetRotationXAxis(const float Angle)
	{
		Rotation.RotationXAxis(Angle);
		return *this;
	}

	inline Transform& SetRotationYAxis(const float Angle)
	{
		Rotation.RotationYAxis(Angle);
		return *this;
	}

	inline Transform& SetRotationZAxis(const float Angle)
	{
		Rotation.RotationZAxis(Angle);
		return *this;
	}

	inline Transform& SetRotationAxis(const Vector3& Axis, const float Angle)
	{
		Rotation.RotationAxis(Axis, Angle);
		return *this;
	}

	inline Transform& SetRotation(const Quaternion& InRotation)
	{
		this->Rotation = InRotation;
		return *this;
	}

	inline Transform& SetRotation(const float X, const float Y, const float Z, const float W)
	{
		Rotation = Quaternion(X, Y, Z, W);
		return *this;
	}

	inline Transform& SetRotation(const Vector3& InRotation)
	{
		this->Rotation.RotationXAxis(InRotation.x);
		this->Rotation.RotationYAxis(InRotation.y);
		this->Rotation.RotationZAxis(InRotation.z);
		return *this;
	}

	inline Transform& SetRotation(const float X, const float Y, const float Z)
	{
		Rotation.RotationXAxis(X);
		Rotation.RotationYAxis(Y);
		Rotation.RotationZAxis(Z);
		return *this;
	}

	inline Quaternion GetRotation() const { return Rotation; }

	inline Matrix GetMatrix() const
	{
		return Matrix::Scaling(Scalling) * Rotation.GetRotationMatrix() * Matrix::Translation(Translation);
	}

	inline void SetMatrix(const Matrix& InMatrix)
	{
		InMatrix.Decompose(Translation, Scalling, Rotation);
	}

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(Translation),
			CEREAL_NVP(Scalling),
			CEREAL_NVP(Rotation)
		);
	}
protected:
private:
	Vector3 Translation;
	Vector3 Scalling;
	Quaternion Rotation;
};

NAMESPACE_END(Math)
