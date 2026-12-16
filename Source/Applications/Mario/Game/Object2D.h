#pragma once

#include "D3DMath.h"

class Object2D
{
public:
	enum eType
	{
		eBrickDebris,
		eBullet,
		eCoin,
		eExplode,
		eFlower,
		eMario,
		eMushroom,
		eTile,
		eMonster,
		eWalkingTurtle,
		eFlyingTurtle,
		eTypeCount
	};

	enum eOrientation
	{
		eLeft,
		eRight
	};

	enum eMotion
	{
		eNone,
		eStatic,
		eWalk,
		eCrouch,
		eJump,
		eStop,
		eSlide,
		eDead,
		eUpsidedown
	};

	enum eTileAttribute
	{
		eWidth = 32,
		eHeight = 32,
		eGravity = 1200
	};

	struct Area
	{
		uint32_t Left = 0U;
		uint32_t Top = 0U;   /// Coordinate in window

		uint32_t ObjectWidth = 0U;
		uint32_t ObjectHeight = 0U;

		uint32_t UVX = 0U;
		uint32_t UVY = 0U;
	};

	struct State
	{
		eOrientation Orientation = eLeft;
		eMotion Motion = eNone;

		uint32_t TexCount = 1U;
		uint32_t TexIndex = 0U;
	};

	Object2D() = default;
	virtual ~Object2D() = default;

	Object2D(eType type, uint32_t width, uint32_t height, uint32_t left = 0U, uint32_t top = 0U);

	inline const class Image *GetImage() const
	{
		assert(ImagePtr);
		return ImagePtr;
	}

	inline const Area &GetArea() const
	{
		return AreaData;
	}

	inline const State &GetState() const
	{
		return StateData;
	}

	inline void UpdateState(eOrientation orientation, eMotion motion)
	{
		StateData.Orientation = orientation;
		StateData.Motion = motion;
	}

	inline void UpdateArea(uint32_t top, uint32_t left, uint32_t width, uint32_t height, uint32_t uvX, uint32_t uvY)
	{
		AreaData.Top = top;
		AreaData.Left = left;
		AreaData.ObjectWidth = width;
		AreaData.ObjectHeight = height;
		AreaData.UVX = uvX;
		AreaData.UVY = uvY;
	}

	inline uint32_t GetObjectWidth() const
	{
		assert(ObjectWidth > 0U);
		return ObjectWidth;
	}

	inline uint32_t GetObjectHeight() const
	{
		assert(ObjectHeight > 0U);
		return ObjectHeight;
	}

	void virtual Update(float /*elapseTime*/) {}

	bool IsCollide(const Object2D &object);
	bool IsCollide(const class Map &map);
protected:
	eType Type = eTypeCount;

	Area AreaData;
	State StateData;

	uint32_t ObjectWidth = 0U;
	uint32_t ObjectHeight = 0U;

	Vec2 Velocity = {};
	Vec2 Acceleration = {};

	const class Image *ImagePtr = nullptr;
	typedef Object2D Base;
private:
};
