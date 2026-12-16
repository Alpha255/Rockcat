#pragma once

#include "RenderApp.h"
#include "D3DGeometry.h"
#include "D3DView.h"
#include "D3DState.h"

class AppAlphaBlend : public RenderApp
{
public:
	AppAlphaBlend() = default;
	~AppAlphaBlend() = default;

	virtual void Initialize() override;
	virtual void RenderScene() override;
protected:
private:
	Geometry::Mesh FloorMesh;
	Geometry::Mesh CubeMesh;
	Geometry::Mesh WindowMesh;

	D3DVertexShader VertexShader;
	D3DPixelShader PixelShader;

	D3DBuffer CBufferVS;

	D3DShaderResourceView TexFloor;
	D3DShaderResourceView TexCube;
	D3DShaderResourceView TexWindow;

	D3DBlendState AlphaBlend;

	bool bAlphaBlend = true;
};
