#include "Asset/AssetImporters/TextureLoader.h"
#include "Core/SpdLogging.h"
#include "Rendering/RHI/RHIFormat.h"

#if PLATFORM_WINDOWS
#include <dxgiformat.h>
#else
using DXGI_FORMAT = uint32_t;
#endif

#include "Asset/AssetImporters/DDS.h"

#pragma warning(push)
#pragma warning(disable:4244)
#include <stb_image.h>
#pragma warning(pop)

namespace
{
#if PLATFORM_WINDOWS
	DXGI_FORMAT GetDXGIFormat(const DirectX::DDS_PIXELFORMAT& PixelFormat)
	{
#define GET_FORMAT_BITMASK(R, G, B, A, Format) \
	if (PixelFormat.RBitMask == R && PixelFormat.GBitMask == G && PixelFormat.BBitMask == B && PixelFormat.ABitMask == A) \
	{ \
		return Format; \
	} else

#define GET_FORMAT_FOURCC(ch0, ch1, ch2, ch3, Format) \
	if (MAKEFOURCC(ch0, ch1, ch2, ch3) == PixelFormat.fourCC) \
	{ \
		return Format; \
	} else

#define GET_FORMAT_END {}

		if (PixelFormat.flags & DDS_RGB)
		{
			switch (PixelFormat.RGBBitCount)
			{
			case 32u:
				GET_FORMAT_BITMASK(0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000, DXGI_FORMAT_R8G8B8A8_UNORM)
				GET_FORMAT_BITMASK(0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000, DXGI_FORMAT_B8G8R8A8_UNORM)
				GET_FORMAT_BITMASK(0x00ff0000, 0x0000ff00, 0x000000ff, 0, DXGI_FORMAT_B8G8R8X8_UNORM)
				GET_FORMAT_BITMASK(0x3ff00000, 0x000ffc00, 0x000003ff, 0xc0000000, DXGI_FORMAT_R10G10B10A2_UNORM)
				GET_FORMAT_BITMASK(0x0000ffff, 0xffff0000, 0, 0, DXGI_FORMAT_R16G16_UNORM)
				GET_FORMAT_BITMASK(0xffffffff, 0, 0, 0, DXGI_FORMAT_R32_FLOAT)
				GET_FORMAT_END
				break;
			case 16:
				GET_FORMAT_BITMASK(0x7c00, 0x03e0, 0x001f, 0x8000, DXGI_FORMAT_B5G5R5A1_UNORM)
				GET_FORMAT_BITMASK(0xf800, 0x07e0, 0x001f, 0, DXGI_FORMAT_B5G6R5_UNORM)
				GET_FORMAT_BITMASK(0x0f00, 0x00f0, 0x000f, 0xf000, DXGI_FORMAT_B4G4R4A4_UNORM)
				GET_FORMAT_END
				break;
			}
		}
		else if (PixelFormat.flags & DDS_LUMINANCE)
		{
			if (8 == PixelFormat.RGBBitCount)
			{
				GET_FORMAT_BITMASK(0xff, 0, 0, 0, DXGI_FORMAT_R8_UNORM)
				GET_FORMAT_BITMASK(0x00ff, 0, 0, 0xff00, DXGI_FORMAT_R8G8_UNORM)
				GET_FORMAT_END
			}
			if (16 == PixelFormat.RGBBitCount)
			{
				GET_FORMAT_BITMASK(0xffff, 0, 0, 0, DXGI_FORMAT_R16_UNORM)
				GET_FORMAT_BITMASK(0x00ff, 0, 0, 0xff00, DXGI_FORMAT_R8G8_UNORM)
				GET_FORMAT_END
			}
		}
		else if (PixelFormat.flags & DDS_ALPHA)
		{
			if (8 == PixelFormat.RGBBitCount)
			{
				return DXGI_FORMAT_A8_UNORM;
			}
		}
		else if (PixelFormat.flags & DDS_BUMPDUDV)
		{
			if (16 == PixelFormat.RGBBitCount)
			{
				GET_FORMAT_BITMASK(0x00ff, 0xff00, 0, 0, DXGI_FORMAT_R8G8_SNORM)
				GET_FORMAT_END
			}

			if (32 == PixelFormat.RGBBitCount)
			{
				GET_FORMAT_BITMASK(0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000, DXGI_FORMAT_R8G8B8A8_SNORM)
				GET_FORMAT_BITMASK(0x0000ffff, 0xffff0000, 0, 0, DXGI_FORMAT_R16G16_SNORM)
				GET_FORMAT_END
			}
		}
		else if (PixelFormat.flags & DDS_FOURCC)
		{
			GET_FORMAT_FOURCC('D', 'X', 'T', '1', DXGI_FORMAT_BC1_UNORM)
			GET_FORMAT_FOURCC('D', 'X', 'T', '3', DXGI_FORMAT_BC2_UNORM)
			GET_FORMAT_FOURCC('D', 'X', 'T', '5', DXGI_FORMAT_BC3_UNORM)
			GET_FORMAT_FOURCC('D', 'X', 'T', '2', DXGI_FORMAT_BC2_UNORM)
			GET_FORMAT_FOURCC('D', 'X', 'T', '4', DXGI_FORMAT_BC3_UNORM)
			GET_FORMAT_FOURCC('A', 'T', 'I', '1', DXGI_FORMAT_BC4_UNORM)
			GET_FORMAT_FOURCC('B', 'C', '4', 'U', DXGI_FORMAT_BC4_UNORM)
			GET_FORMAT_FOURCC('B', 'C', '4', 'S', DXGI_FORMAT_BC4_SNORM)
			GET_FORMAT_FOURCC('A', 'T', 'I', '2', DXGI_FORMAT_BC5_UNORM)
			GET_FORMAT_FOURCC('B', 'C', '5', 'U', DXGI_FORMAT_BC5_UNORM)
			GET_FORMAT_FOURCC('B', 'C', '5', 'S', DXGI_FORMAT_BC5_SNORM)
			GET_FORMAT_FOURCC('R', 'G', 'B', 'G', DXGI_FORMAT_R8G8_B8G8_UNORM)
			GET_FORMAT_FOURCC('G', 'R', 'G', 'B', DXGI_FORMAT_G8R8_G8B8_UNORM)
			GET_FORMAT_FOURCC('Y', 'U', 'Y', '2', DXGI_FORMAT_YUY2)
			GET_FORMAT_END

			switch (PixelFormat.fourCC)
			{
			case 36:  return DXGI_FORMAT_R16G16B16A16_UNORM;
			case 110: return DXGI_FORMAT_R16G16B16A16_SNORM;
			case 111: return DXGI_FORMAT_R16_FLOAT;
			case 112: return DXGI_FORMAT_R16G16_FLOAT;
			case 113: return DXGI_FORMAT_R16G16B16A16_FLOAT;
			case 114: return DXGI_FORMAT_R32_FLOAT;
			case 115: return DXGI_FORMAT_R32G32_FLOAT;
			case 116: return DXGI_FORMAT_R32G32B32A32_FLOAT;
			}
		}

		return DXGI_FORMAT_UNKNOWN;

#undef GET_FORMAT_BITMASK
#undef GET_FORMAT_FOURCC
#undef GET_FORMAT_END
	}
#endif
}

TextureLoader::TextureLoader()
	: AssetLoader({
		".jpeg",
		".jpg",
		".png",
		".bmp",
		".tga",
		".psd",
		".hdr",
		GetDDSExtension()
	})
{
	LOG_INFO(LogAsset, "Use stb_image @2.3");
}

std::shared_ptr<Asset> TextureLoader::CreateAsset(const std::filesystem::path& Path)
{
	return std::make_shared<TextureAsset>(Path);
}

bool TextureLoader::Load(Asset& Target)
{
	auto& Image = Cast<TextureAsset>(Target);
	auto FileData = Image.ReadBinaryData();
	if (!FileData || !FileData->IsValid())
	{
		LOG_ERROR(LogAsset, "Failed to read texture file \"{}\"", Image.GetPath().string());
		return false;
	}

	Image.m_BulkData = *FileData;
	return IsDDSTexture(Target.GetExtension()) ? LoadDDS(Image) : LoadStb(Image);
}

bool TextureLoader::LoadStb(TextureAsset& Image)
{
	const int32_t DataSize = static_cast<int32_t>(Image.m_BulkData.GetSize());
	const stbi_uc* Data = reinterpret_cast<const stbi_uc*>(Image.m_BulkData.GetRawData());

	int32_t Width = 0;
	int32_t Height = 0;
	int32_t OriginalChannels = 0;
	if (!stbi_info_from_memory(Data, DataSize, &Width, &Height, &OriginalChannels))
	{
		LOG_ERROR(LogAsset, "Couldn't parse image header of \"{}\": {}", Image.GetPath().string(), stbi_failure_reason());
		return false;
	}

	const bool IsHDR = stbi_is_hdr_from_memory(Data, DataSize) != 0;

	if (IsHDR)
	{
		int32_t Channels = 0;
		float* Pixels = stbi_loadf_from_memory(Data, DataSize, &Width, &Height, &Channels, STBI_rgb_alpha);
		if (!Pixels)
		{
			LOG_ERROR(LogAsset, "Failed to load HDR image \"{}\": {}", Image.GetPath().string(), stbi_failure_reason());
			return false;
		}

		Image.m_Width = static_cast<uint32_t>(Width);
		Image.m_Height = static_cast<uint32_t>(Height);
		Image.m_Depth = 1u;
		Image.m_NumArrayLayers = 1u;
		Image.m_NumMips = 1u;
		Image.m_Dimension = ERHITextureDimension::T_2D;
		Image.m_Format = ERHIFormat::RGBA32_Float;
		const size_t PixelCount = static_cast<size_t>(Width) * static_cast<size_t>(Height);
		Image.m_BulkData = DataBlock(PixelCount * 4u * sizeof(float), Pixels);
		stbi_image_free(Pixels);
		return true;
	}

	int32_t Channels = 0;
	stbi_uc* Pixels = stbi_load_from_memory(Data, DataSize, &Width, &Height, &Channels, STBI_rgb_alpha);
	if (!Pixels)
	{
		LOG_ERROR(LogAsset, "Failed to load image \"{}\": {}", Image.GetPath().string(), stbi_failure_reason());
		return false;
	}

	Image.m_Width = static_cast<uint32_t>(Width);
	Image.m_Height = static_cast<uint32_t>(Height);
	Image.m_Depth = 1u;
	Image.m_NumArrayLayers = 1u;
	Image.m_NumMips = 1u;
	Image.m_Dimension = ERHITextureDimension::T_2D;
	Image.m_Format = ERHIFormat::RGBA8_UNorm_SRGB;
	const size_t PixelCount = static_cast<size_t>(Width) * static_cast<size_t>(Height);
	Image.m_BulkData = DataBlock(PixelCount * 4u, Pixels);
	stbi_image_free(Pixels);
	return true;
}

bool TextureLoader::LoadDDS(TextureAsset& Image)
{
#if !PLATFORM_WINDOWS
	LOG_ERROR(LogAsset, "DDS textures are not supported on this platform: \"{}\"", Image.GetPath().string());
	return false;
#else
	const size_t DataSize = Image.m_BulkData.GetSize();
	const uint8_t* Data = reinterpret_cast<const uint8_t*>(Image.m_BulkData.GetRawData());

	if (!Data || DataSize < sizeof(uint32_t) + sizeof(DirectX::DDS_HEADER))
	{
		LOG_ERROR(LogAsset, "Invalid DDS file: \"{}\"", Image.GetPath().string());
		return false;
	}

	if (*reinterpret_cast<const uint32_t*>(Data) != DirectX::DDS_MAGIC)
	{
		LOG_ERROR(LogAsset, "Invalid DDS magic: \"{}\"", Image.GetPath().string());
		return false;
	}

	const DirectX::DDS_HEADER* Header = reinterpret_cast<const DirectX::DDS_HEADER*>(Data + sizeof(uint32_t));
	if (Header->size != sizeof(DirectX::DDS_HEADER) || Header->ddspf.size != sizeof(DirectX::DDS_PIXELFORMAT))
	{
		LOG_ERROR(LogAsset, "Invalid DDS header: \"{}\"", Image.GetPath().string());
		return false;
	}

	const bool DXT10Header =
		(Header->ddspf.flags & DDS_FOURCC) &&
		(Header->ddspf.fourCC == MAKEFOURCC('D', 'X', '1', '0'));

	size_t Offset = sizeof(uint32_t) + sizeof(DirectX::DDS_HEADER);
	if (DXT10Header)
	{
		Offset += sizeof(DirectX::DDS_HEADER_DXT10);
	}
	if (DataSize <= Offset)
	{
		LOG_ERROR(LogAsset, "DDS file has no pixel data: \"{}\"", Image.GetPath().string());
		return false;
	}

	Image.m_Width = Header->width;
	Image.m_Height = Header->height;
	Image.m_Depth = Header->depth == 0u ? 1u : Header->depth;
	Image.m_NumMips = Header->mipMapCount == 0u ? 1u : Header->mipMapCount;
	Image.m_NumArrayLayers = 1u;
	Image.m_Dimension = ERHITextureDimension::T_2D;

	ERHIFormat Format = ERHIFormat::Unknown;
	if (DXT10Header)
	{
		const DirectX::DDS_HEADER_DXT10* DXTHeader = reinterpret_cast<const DirectX::DDS_HEADER_DXT10*>(Data + sizeof(uint32_t) + sizeof(DirectX::DDS_HEADER));
		Image.m_NumArrayLayers = DXTHeader->arraySize == 0u ? 1u : DXTHeader->arraySize;
		Format = RHI::DXGIFormatToRHIFormat(DXTHeader->dxgiFormat);

		switch (DXTHeader->resourceDimension)
		{
		case 2u: /// D3D11_RESOURCE_DIMENSION_TEXTURE1D
			Image.m_Height = 1u;
			Image.m_Depth = 1u;
			Image.m_Dimension = Image.m_NumArrayLayers > 1u ? ERHITextureDimension::T_1D_Array : ERHITextureDimension::T_1D;
			break;
		case 3u: /// D3D11_RESOURCE_DIMENSION_TEXTURE2D
			if (DXTHeader->miscFlag & 0x4u) /// D3D11_RESOURCE_MISC_TEXTURECUBE
			{
				Image.m_Dimension = Image.m_NumArrayLayers > 1u ? ERHITextureDimension::T_Cube_Array : ERHITextureDimension::T_Cube;
				Image.m_NumArrayLayers *= 6u;
			}
			else
			{
				Image.m_Dimension = Image.m_NumArrayLayers > 1u ? ERHITextureDimension::T_2D_Array : ERHITextureDimension::T_2D;
			}
			Image.m_Depth = 1u;
			break;
		case 4u: /// D3D11_RESOURCE_DIMENSION_TEXTURE3D
			Image.m_Dimension = ERHITextureDimension::T_3D;
			break;
		default:
			LOG_ERROR(LogAsset, "Unsupported DDS resource dimension in \"{}\"", Image.GetPath().string());
			return false;
		}
	}
	else
	{
		Format = RHI::DXGIFormatToRHIFormat(static_cast<uint32_t>(GetDXGIFormat(Header->ddspf)));
		if (Header->flags & DDS_HEADER_FLAGS_VOLUME)
		{
			Image.m_Dimension = ERHITextureDimension::T_3D;
		}
		else if (Header->caps2 & DDS_CUBEMAP)
		{
			if ((Header->caps2 & DDS_CUBEMAP_ALLFACES) != DDS_CUBEMAP_ALLFACES)
			{
				LOG_ERROR(LogAsset, "Incomplete cubemap DDS in \"{}\"", Image.GetPath().string());
				return false;
			}

			Image.m_Dimension = ERHITextureDimension::T_Cube;
			Image.m_NumArrayLayers = 6u;
		}
	}

	if (Format == ERHIFormat::Unknown)
	{
		LOG_ERROR(LogAsset, "Unsupported DDS pixel format in \"{}\"", Image.GetPath().string());
		return false;
	}

	Image.m_Format = Format;
	Image.m_BulkData = DataBlock(DataSize - Offset, Data + Offset);
	return true;
#endif
}
