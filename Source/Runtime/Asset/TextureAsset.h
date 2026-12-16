#pragma once

#include "Asset/Asset.h"
#include "Rendering/RHI/RHITexture.h"

class TextureAsset : public Asset
{
public:
	using Asset::Asset;

	inline uint32_t GetWidth() const { return Width; }
	inline uint32_t GetHeight() const { return Height; }
	inline uint32_t GetDepth() const { return Depth; }
	inline uint32_t GetNumArrayLayers() const { return NumArrayLayers; }
	inline uint32_t GetNumMips() const { return NumMips; }
	inline ERHITextureDimension GetDimension() const { return Dimension; }
	inline ERHIFormat GetFormat() const { return Format; }
	inline const DataBlock& GetBulkData() const { return BulkData; }
private:
	friend class TextureLoader;

	uint32_t Width = 0u;
	uint32_t Height = 0u;
	uint32_t Depth = 1u;
	uint32_t NumArrayLayers = 1u;
	uint32_t NumMips = 1u;
	ERHITextureDimension Dimension = ERHITextureDimension::T_2D;
	ERHIFormat Format = ERHIFormat::RGBA8_UNorm_SRGB;
	DataBlock BulkData;
};
