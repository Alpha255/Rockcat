#pragma once

#include "Common.h"
#include "D3DView.h"

class Image
{
public:
	enum eType
	{
		eBmp,
		ePng,
		eJpg,
		eDds,
		eTypeCount
	};

	Image() = default;
	~Image() = default;

	void Create(const char *pFileName);

	inline uint32_t GetWidth() const 
	{
		assert(Width);
		return Width;
	}

	inline uint32_t GetHeight() const
	{
		assert(Height);
		return Height;
	}

	inline const byte *Data() const
	{
		assert(eBmp == ImageType && pData);
		return pData.get();
	}

	inline const LPBITMAPINFO GetBitmapInfo() const
	{
		assert(eBmp == ImageType);
		return (LPBITMAPINFO)BitmapInfo.get();
	}

	inline const D3DShaderResourceView &GetShaderResourceView() const
	{
		assert(eDds == ImageType);
		return ShaderResourceView;
	}
protected:
	void CreateAsBmp(const char *pFilePath);
	void CreateAsDds(const char *pFileName);
private:
	uint32_t Width = 0U;
	uint32_t Height = 0U;
	eType ImageType = eTypeCount;

	std::shared_ptr<byte> pData = nullptr;
	std::shared_ptr<BITMAPINFO> BitmapInfo = nullptr;

	D3DShaderResourceView ShaderResourceView;
};
