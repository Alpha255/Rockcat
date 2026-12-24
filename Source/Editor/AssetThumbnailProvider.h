#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>

struct AssetThumbnail
{
	uint64_t TextureId = 0u;
	float AspectRatio = 1.0f;
	uint32_t Width = 0u;
	uint32_t Height = 0u;
};

using FAssetThumbnailProvider = std::function<AssetThumbnail(const std::filesystem::path&)>;
