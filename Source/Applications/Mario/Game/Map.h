#pragma once

#include "Common.h"
#include "Object2D.h"
#include "Image.h"

class Map
{
public:
	enum eMapAttribute
	{
		eObjectWidth = 32U,
		eObjectHeight = 32U,
		eObjectCount = 16U,
		eMapCount = 2U
	};

	Map() = default;
	~Map() = default;

	void Create(const char *pFileName);

	void HorizontalScrolling(int32_t delta);

	inline void Update(int32_t x, int32_t y, char data)
	{
		uint32_t index = y * Width + x;

		DynamicMarks.get()[index] = data;
	}

	inline int32_t GetLeft()
	{
		return Left;
	}

	inline uint32_t GetWidth()
	{
		assert(Width);
		return Width;
	}

	inline uint32_t GetHeight()
	{
		assert(Height);
		return Height;
	}

	inline char GetStaticMark(uint32_t index)
	{
		assert(StaticMarks);
		return StaticMarks.get()[index];
	}

	inline char GetDynamicMark(uint32_t index)
	{
		assert(DynamicMarks);
		return DynamicMarks.get()[index];
	}

	inline Object2D *GetMapObject()
	{
		return &ImageObject;
	}

	inline uint32_t GetUVYStart() const
	{
		return UVYStart;
	}

	inline bool IsDarkMode() const
	{
		return 1U == DarkBg;
	}

	inline bool IsValid() const
	{
		return bIsValid;
	}

protected:
	void RegisterNPCs(std::ifstream &mapFile);
private:
	uint32_t DarkBg = 0U;
	uint32_t Width = 0U;
	uint32_t Height = 0U;
	uint32_t UVYStart = 0U;

	int32_t Left = 0U;
	bool bIsValid = false;

	Object2D ImageObject;

	std::shared_ptr<char> StaticMarks = nullptr;
	std::shared_ptr<char> DynamicMarks = nullptr;
};
