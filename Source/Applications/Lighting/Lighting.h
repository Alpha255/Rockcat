#pragma once

#include "RenderApp.h"
#include "D3DGeometry.h"
#include "D3DLighting.h"

class AppLighting : public RenderApp
{
public:
	enum eShadingMode
	{
		eFlat,
		eGouraud,
		ePhong,
		eBlinnPhong,
		eShadingModeCount
	};

	AppLighting() = default;
	~AppLighting() = default;

	virtual void Initialize() override;
	virtual void RenderScene() override;
protected:
private:
	Geometry::Mesh FlatSphere;
	Geometry::Mesh Sphere;

	D3DVertexShader VertexShader[eShadingModeCount];
	D3DPixelShader PixelShader[eShadingModeCount];

	D3DBuffer CBufferVS;
	D3DBuffer CBufferPS;

	Material SphereMaterial;

	eShadingMode ShadingMode = eFlat;
};
