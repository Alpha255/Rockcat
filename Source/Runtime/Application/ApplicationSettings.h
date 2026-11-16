#pragma once

#include "Asset/JsonAsset.h"
#include "Application/Window.h"

enum class ERenderBackend
{
	Software,
	Vulkan,
	D3D12,
	D3D11,
	OpenGL,
	Num
};

struct ApplicationSettings : public JsonAsset<ApplicationSettings>
{
	using BaseClass::BaseClass;

	uint32_t WindowWidth = 1280u;
	uint32_t WindowHeight = 720u;
	EWindowMode WindowMode = EWindowMode::Windowed;

	ERenderBackend RenderBackend = ERenderBackend::Vulkan;

	template<class Archive>
	void serialize(Archive& Ar)
	{
		Ar(
			CEREAL_NVP(WindowWidth),
			CEREAL_NVP(WindowHeight),
			CEREAL_NVP_ENUM(EWindowMode, WindowMode),
			CEREAL_NVP_ENUM(ERenderBackend, RenderBackend)
		);
	}
};