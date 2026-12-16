#pragma once

#include "Core/Math/Color.h"
#include "Core/Name.h"

class Light
{
public:
	enum class ELightType
	{
		Directional,
		Point,
		Spot,
		Area
	};

	Light() = default;
	Light(FName&& Name)
		: Color(Math::Color::White)
		, LightName(std::move(Name))
	{
	}

	const Math::Color& GetColor() const { return Color; }
	void SetColor(const Math::Color& Value) { Color = Value; }

	const FName& GetName() const { return LightName; }
	inline void SetName(FName&& Name) { LightName = std::move(Name); }

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(Color),
			CEREAL_NVP(LightName)
		);
	}

	virtual ELightType GetType() const = 0;
protected:
	Math::Color Color;
	FName LightName;
};

class DirectionalLight final : public Light
{
public:
	using Light::Light;

	ELightType GetType() const override final { return ELightType::Directional; }

	float GetIrradiance() const { return Irradiance; }
	void SetIrradiance(float Irradiance) { this->Irradiance = Irradiance; }

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_BASE(Light),
			CEREAL_NVP(Irradiance)
		);
	}
protected:
private:
	float Irradiance = 1.0f;
};

class PointLight : public Light
{
public:
	using Light::Light;

	ELightType GetType() const override { return ELightType::Point; }

	float GetIntensity() const { return Intensity; }
	void SetIntensity(float Intensity) { this->Intensity = Intensity; }

	float GetRadius() const { return Radius; }
	void SetRadius(float Radius) { this->Radius = Radius; }

	float GetRange() const { return Range; }
	void SetRange(float Range) { this->Range = Range; }

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_BASE(Light),
			CEREAL_NVP(Intensity),
			CEREAL_NVP(Radius),
			CEREAL_NVP(Range)
		);
	}
protected:
private:
	float Intensity = 1.0f;
	float Radius = 0.0f;
	float Range = 0.0f;
};

class SpotLight final : public PointLight
{
public:
	using PointLight::PointLight;

	ELightType GetType() const override final { return ELightType::Spot; }

	float GetInnerAngle() const { return InnerAngle; }
	void SetInnerAngle(float InnerAngle) { this->InnerAngle = InnerAngle; }

	float GetOuterAngle() const { return OuterAngle; }
	void SetOuterAngle(float OuterAngle) { this->OuterAngle = OuterAngle; }

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_BASE(Light),
			CEREAL_NVP(InnerAngle),
			CEREAL_NVP(OuterAngle)
		);
	}
protected:
private:
	float InnerAngle = 180.0f;
	float OuterAngle = 180.0f;
};

class AreaLight final : public Light
{
public:
	using Light::Light;

	ELightType GetType() const override final { return ELightType::Area; }

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_BASE(Light)
		);
	}
};
