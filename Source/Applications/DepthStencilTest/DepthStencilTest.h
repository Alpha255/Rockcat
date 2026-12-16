#pragma once

#include "RenderApp.h"
#include "D3DGeometry.h"
#include "D3DState.h"
#include "D3DView.h"

class AppDepthStencilTest : public RenderApp
{
public:
	AppDepthStencilTest() = default;
	~AppDepthStencilTest() = default;

	virtual void Initialize() override;
	virtual void RenderScene() override;
	virtual void Update(float elapsedTime, float totalTime) override;
protected:
	void UpdateConstantBufferVS(const Matrix &world);
	void DrawFloorAndWalls(const Matrix &world);
	void DrawSphere(const Matrix &world);
	void DrawMirror(const Matrix &world);
private:
	D3DShaderResourceView FloorTex;
	D3DShaderResourceView WallTex;
	D3DShaderResourceView MirrorTex;
	D3DShaderResourceView SphereTex;

	D3DVertexShader VertexShader;
	D3DPixelShader PixelShader;

	D3DBlendState NoColorWrite;
	D3DBlendState AlphaBlend;

	D3DDepthStencilState MarkMirror;
	D3DDepthStencilState Reflection;

	D3DBuffer CBufferVS;
	D3DBuffer CBufferPS;

	Vec2 SphereTrans = {};

	Geometry::ObjMesh RoomMesh;
	Geometry::Mesh SphereMesh;
};

