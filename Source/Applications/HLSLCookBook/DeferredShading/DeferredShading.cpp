#include "DeferredShading.h"
#include "Base/DXUTCamera.h"
#include "Colorful/Public/ImGUI.h"

void DeferredShading::PrepareScene()
{
	Bunny.CreateFromFile("bunny.sdkmesh");

	GBuffer.Init(WindowSize.first, WindowSize.second);
	LightControllerInstance.Init();

	VertexShader.Create("DeferredShading\\DeferredShading.hlsl", "VSMain");
	PixelShader.Create("DeferredShading\\DeferredShading.hlsl", "PSMain");

	CBufferVS.CreateAsUniformBuffer(sizeof(ConstantBufferVS), eGpuReadCpuWrite);
	CBufferPS.CreateAsUniformBuffer(sizeof(ConstantBufferPS), eGpuReadCpuWrite);
}

void DeferredShading::RenderScene()
{
	ConstantBufferVS CBufferVS;
	ConstantBufferPS CBufferPS;

    REngine::Instance().SetViewport(RViewport(0.0f, 0.0f, (float)WindowSize.first, (float)WindowSize.second));

	CBufferVS.World = Matrix::Transpose(Camera.GetWorldMatrix());
	CBufferVS.WVP = Matrix::Transpose(Camera.GetWVPMatrix());
	this->CBufferVS.Update(&CBufferVS, sizeof(ConstantBufferVS));

	CBufferPS.LightSpecular = LightControllerInstance.GetLightSpecular((eLightType)LightingType);
	this->CBufferPS.Update(&CBufferPS, sizeof(ConstantBufferPS));

	REngine::Instance().SetVertexShader(VertexShader);
	REngine::Instance().SetPixelShader(PixelShader);
	REngine::Instance().SetUniformBuffer(this->CBufferVS, 0U, eVertexShader);
	REngine::Instance().SetUniformBuffer(this->CBufferPS, 0U, ePixelShader);

	GBuffer.Bind();
	Bunny.Draw(Camera);
	GBuffer.UnBind();

	REngine::Instance().ResetDefaultRenderTargetView();

	Matrix proj = Camera.GetProjMatrix();
	Vec4 perspective = Vec4(1.0f / proj._11, 1.0f / proj._22, proj._43, -proj._33);

	LightControllerInstance.TurnonTheLights((eLightType)LightingType, GBuffer, perspective, Camera.GetViewMatrix());

	GBuffer.VisulizeGBuffer(bVisualizeGBuffer, perspective);

	ImGui::Checkbox("VisualizeGBuffer", &bVisualizeGBuffer);
	ImGui::Combo("LightingType", &LightingType, "Point\0Directional\0Spot\0Capsule");
}

void DeferredShading::ResizeWindow(uint32_t width, uint32_t height)
{
	BaseClass::ResizeWindow(width, height);

	GBuffer.Resize(width, height);
}
