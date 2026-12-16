#include "Object2D.h"

#include "Image.h"
#include "Engine.h"

Object2D::Object2D(eType type, uint32_t width, uint32_t height, uint32_t left, uint32_t top)
	: Type(type)
	, ObjectWidth(width)
	, ObjectHeight(height)
{
	ImagePtr = Engine::Instance().GetImage(type);
	assert(ImagePtr);

	AreaData.Left = left;
	AreaData.Top = top;
}
