#pragma once

#include "Public/IRenderApplication.h"
#include "Colorful/Public/Model.h"
#include "D3DGeometryBuffer.h"
#include "LightController.h"

class DeferredShading : public IRenderApplication
{
public:
	DeferredShading() = default;
	~DeferredShading() = default;

	void PrepareScene() override;
	void RenderScene() override;
	void ResizeWindow(uint32_t width, uint32_t height) override;
protected:
	struct ConstantBufferVS
	{
		Matrix World;
		Matrix WVP;
	};

	struct ConstantBufferPS
	{
		Vec4 LightSpecular;
	};
private:
	D3DGeometryBuffer GBuffer;
	LightController LightControllerInstance;

	RVertexShader VertexShader;
	RPixelShader PixelShader;

	RBuffer CBufferVS;
	RBuffer CBufferPS;

	Geometry::Model Bunny;

	int32_t LightingType = eDirectionalLight;
	bool bVisualizeGBuffer = true;
};
