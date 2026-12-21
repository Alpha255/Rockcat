#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>

struct AssetThumbnail
{
	uint64_t TextureId = 0u;
	float AspectRatio = 1.0f;
};

using FAssetThumbnailProvider = std::function<AssetThumbnail(const std::filesystem::path&)>;
