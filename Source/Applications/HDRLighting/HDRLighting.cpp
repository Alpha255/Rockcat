#include "HDRLighting.h"
#include "D3DEngine.h"
#include "Camera.h"

void AppHDRLighting::Initialize()
{
	Room.CreateAsBox(15.0f, 3.0f, 20.0f);

	VertexShader.Create("HDRLighting.hlsl", "VSMain");
	PixelShader.Create("HDRLighting.hlsl", "PSMain");

	CBufferVS.CreateAsConstantBuffer(sizeof(Matrix), D3DBuffer::eGpuReadCpuWrite);

	DiffuseTex.Create("brick01.dds");
}

void AppHDRLighting::RenderScene()
{
	D3DEngine::Instance().ResetDefaultRenderSurfaces();
	D3DEngine::Instance().SetViewport(D3DViewport(0.0f, 0.0f, (float)Width, (float)Height));

	D3DEngine::Instance().SetVertexShader(VertexShader);
	D3DEngine::Instance().SetPixelShader(PixelShader);
	D3DEngine::Instance().SetConstantBuffer(CBufferVS, 0U, D3DShader::eVertexShader);

	Matrix wvp = Matrix::Transpose(Camera->GetWVPMatrix());
	CBufferVS.Update(&wvp, sizeof(Matrix));

	D3DEngine::Instance().SetRasterizerState(D3DStaticState::SolidNoneCulling);
	D3DEngine::Instance().SetShaderResourceView(DiffuseTex, 0U, D3DShader::ePixelShader);
	D3DEngine::Instance().SetSamplerState(D3DStaticState::LinearSampler, 0U, D3DShader::ePixelShader);

	Room.Draw();
}
