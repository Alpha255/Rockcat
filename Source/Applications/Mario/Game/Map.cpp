#include "Map.h"
#include "System.h"
#include "Image.h"
#include "GameApplication.h"
#include "Engine.h"
#include "ResourceFile.h"

#include <string>
#include <fstream>

void Map::Create(const char *pFileName)
{
	assert(pFileName);

	ResourceFile map(pFileName);
	std::ifstream mapFile(map.GetFilePath(), std::ios::in);

	assert(mapFile.good());

	mapFile >> DarkBg;

	mapFile >> Width >> Height;
	assert(Width && Height);
	size_t size = Width * Height;
	char *pStaticMarks = new char[size]();
	char *pDynamicMarks = new char[size]();
	assert(pStaticMarks && pDynamicMarks);

	/// Static objects, such cloud, hill, etc.
	char *pObject = pStaticMarks;
	int content = 0;
	for (uint32_t i = 0U; i < Height; ++i)
	{
		for (uint32_t j = 0U; j < Width; ++j)
		{
			mapFile >> content;
			*pObject++ = (char)content - 1;
		}
	}

	/// Dynamic objects, such as coin mark, brick, tube, etc.
	pObject = pDynamicMarks;
	for (uint32_t i = 0U; i < Height; ++i)
	{
		for (uint32_t j = 0U; j < Width; ++j)
		{
			mapFile >> content;
			*pObject++ = (char)content - 1;
		}
	}

	/// NPCs
	RegisterNPCs(mapFile);

	mapFile.close();

	StaticMarks.reset(pStaticMarks);
	DynamicMarks.reset(pDynamicMarks);
	ImageObject = Object2D(Object2D::eTile, 32U, 32U);

	UVYStart = ImageObject.GetImage()->GetHeight() - Map::eObjectHeight;

	bIsValid = true;
}

void Map::RegisterNPCs(std::ifstream &mapFile)
{
	uint32_t npcCount = 0U;
	uint32_t left = 0, top = 0;

	for (uint32_t i = Object2D::eMonster; i < Object2D::eTypeCount; ++i)
	{
		/// Monsters
		mapFile >> npcCount;
		for (uint32_t j = 0U; j < npcCount; ++j)
		{
			mapFile >> left;
			mapFile >> top;
			Engine::Instance().AddObject((Object2D::eType)i, left, top);
		}
	}
}

void Map::HorizontalScrolling(int32_t delta)
{
	int32_t mapWidth = Width * (GameApplication::eWidth / eObjectWidth + 8.8);
	Left += delta;
	Left = Left < 0 ? 0 : Left;
	Left = Left >= mapWidth ? mapWidth : Left;
}
