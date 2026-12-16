#pragma once

#include "Public/IRenderApplication.h"
#include "Colorful/Public/Model.h"

class ForwardLighting : public IRenderApplication
{
public:
	ForwardLighting() = default;
	~ForwardLighting() = default;

	void PrepareScene() override;
	void RenderScene() override;
protected:
	inline Vec4 GammaToLinear(const Vec4 &color)
	{
		/// Approximation
		return color * color;
	}
private:
	enum eLightingType
	{
		eHemisphericAmbient,
		eDirectional,
		ePoint,
		eSpot,
		eCapsule,
		eCount
	};

	Geometry::Model Bunny;

	RVertexShader VertexShader;
	RPixelShader PixelShader[eCount];
	RBuffer CBufferVS;
	RBuffer CBufferPS;

	Material BunnyMaterial;

	int32_t LightingType = eHemisphericAmbient;
	bool Wireframe = false;
	bool DrawBoundingBox = false;
};
