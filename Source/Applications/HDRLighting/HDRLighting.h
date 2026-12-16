#pragma once

#include "RenderApp.h"
#include "D3DGeometry.h"
#include "D3DView.h"

class AppHDRLighting : public RenderApp
{
public:
	AppHDRLighting() = default;
	~AppHDRLighting() = default;

	virtual void Initialize() override;
	virtual void RenderScene() override;
protected:
private:
	Geometry::Mesh Room;

	D3DVertexShader VertexShader;
	D3DPixelShader PixelShader;
	D3DBuffer CBufferVS;

	D3DShaderResourceView DiffuseTex;
};
