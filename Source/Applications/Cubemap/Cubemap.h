#pragma once

#include "Camera.h"
#include "RenderApp.h"
#include "D3DSkyBox.h"
#include "D3DLighting.h"

class AppCubemap : public RenderApp
{
public:
	AppCubemap() = default;
	~AppCubemap() = default;

	virtual void Initialize() override;
	virtual void RenderScene() override;
protected:
	void InitCubemapCameras(float cx, float cy, float cz);

	void DrawClutter(const Camera &cam, bool isGenCubemap);
private:
	Geometry::Mesh CubeMesh;
	Geometry::Mesh SphereMesh;

	D3DSkyBox SkyBox;

	D3DVertexShader VertexShader;
	D3DPixelShader PixelShader;

	D3DBuffer CBufferVS;
	D3DBuffer CBufferPS;

	D3DShaderResourceView DiffuseTexCube;
	D3DShaderResourceView DiffuseTexSphere;
	D3DShaderResourceView CubeMap;

	D3DRenderTargetView CubemapRTV[6];
	D3DDepthStencilView CubemapDSV;

	Material MatrialCube;
	Material MatrialSphere;

	D3DViewport CubemapViewport;
	Camera CubemapCamera[6];
};
