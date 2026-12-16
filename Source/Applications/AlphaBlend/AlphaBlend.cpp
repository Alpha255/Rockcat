#include "AlphaBlend.h"
#include "Camera.h"
#include "D3DEngine.h"
#include "ImGUI.h"

void AppAlphaBlend::Initialize()
{
	VertexShader.Create("AlphaBlend.hlsl", "VSMain");
	PixelShader.Create("AlphaBlend.hlsl", "PSMain");

	FloorMesh.CreateAsQuad(10.0f);
	CubeMesh.CreateAsCube(1.0f);
	WindowMesh.CreateAsQuad(1.0f);

	TexFloor.Create("toy_box_diffuse.dds");
	TexCube.Create("wood.dds");
	TexWindow.Create("window.dds");

	CBufferVS.CreateAsConstantBuffer(sizeof(Matrix), D3DBuffer::eGpuReadCpuWrite, nullptr);

	AlphaBlend.Create(false, false, 0U, true,
		D3DState::eSrcAlpha, D3DState::eInvSrcAlpha, D3DState::eAdd,
		D3DState::eOne, D3DState::eZero, D3DState::eAdd,
		D3DState::eColorAll);

	Camera->SetViewRadius(15.0f);
}

void AppAlphaBlend::RenderScene()
{
	D3DEngine::Instance().ResetDefaultRenderSurfaces();
	D3DEngine::Instance().SetViewport(D3DViewport(0.0f, 0.0f, (float)Width, (float)Height));

	D3DEngine::Instance().SetInputLayout(FloorMesh.VertexLayout);

	D3DEngine::Instance().SetVertexShader(VertexShader);
	D3DEngine::Instance().SetPixelShader(PixelShader);

	D3DEngine::Instance().SetSamplerState(D3DStaticState::LinearSampler, 0U, D3DShader::ePixelShader);

	/// Draw floor
	D3DEngine::Instance().SetVertexBuffer(FloorMesh.VertexBuffer, sizeof(Geometry::Vertex), 0U);
	D3DEngine::Instance().SetIndexBuffer(FloorMesh.IndexBuffer, eR32_UInt, 0U);
	Matrix wvp = Matrix::Transpose(Camera->GetWVPMatrix());
	CBufferVS.Update(&wvp, sizeof(Matrix));
	D3DEngine::Instance().SetConstantBuffer(CBufferVS, 0U, D3DShader::eVertexShader);
	D3DEngine::Instance().SetShaderResourceView(TexFloor, 0U, D3DShader::ePixelShader);
	D3DEngine::Instance().SetRasterizerState(D3DStaticState::SolidNoneCulling);
	D3DEngine::Instance().DrawIndexed(6U, 0U, 0, eTriangleList);

	/// Draw cube0
	Matrix translation = Matrix::Translation(-2.0f, 0.0f, -0.51f);
	wvp = Matrix::Transpose(Camera->GetWorldMatrix() * translation * Camera->GetViewMatrix() * Camera->GetProjMatrix());
	CBufferVS.Update(&wvp, sizeof(Matrix));
	D3DEngine::Instance().SetVertexBuffer(CubeMesh.VertexBuffer, sizeof(Geometry::Vertex), 0U, 0U);
	D3DEngine::Instance().SetIndexBuffer(CubeMesh.IndexBuffer, eR32_UInt, 0U);
	D3DEngine::Instance().SetRasterizerState(D3DStaticState::Solid);
	D3DEngine::Instance().SetShaderResourceView(TexCube, 0U, D3DShader::ePixelShader);
	D3DEngine::Instance().DrawIndexed(36U, 0U, 0, eTriangleList);

	/// Draw cube1
	translation = Matrix::Translation(2.0f, 1.0f, -0.51f);
	wvp = Matrix::Transpose(Camera->GetWorldMatrix() * translation * Camera->GetViewMatrix() * Camera->GetProjMatrix());
	CBufferVS.Update(&wvp, sizeof(Matrix));
	D3DEngine::Instance().DrawIndexed(36U, 0U, 0, eTriangleList);

	/// Draw window0
	Matrix rotate = Matrix::RotationAxis(1.0f, 0.0f, 0.0f, 90.0f);
	translation = Matrix::Translation(2.0f, 0.49f, -0.51f);
	wvp = Matrix::Transpose(Camera->GetWorldMatrix() * rotate * translation * Camera->GetViewMatrix() * Camera->GetProjMatrix());
	CBufferVS.Update(&wvp, sizeof(Matrix));
	D3DEngine::Instance().SetVertexBuffer(WindowMesh.VertexBuffer, sizeof(Geometry::Vertex), 0U, 0U);
	D3DEngine::Instance().SetIndexBuffer(WindowMesh.IndexBuffer, eR32_UInt, 0U);
	D3DEngine::Instance().SetShaderResourceView(TexWindow, 0U, D3DShader::ePixelShader);
	D3DEngine::Instance().SetRasterizerState(D3DStaticState::SolidNoneCulling);
	if (bAlphaBlend)
	{
		D3DEngine::Instance().SetBlendState(AlphaBlend);
	}
	D3DEngine::Instance().DrawIndexed(6U, 0U, 0, eTriangleList);

	/// Draw window1
	translation = Matrix::Translation(-2.0f, -0.51f, -0.51f);
	wvp = Matrix::Transpose(Camera->GetWorldMatrix() * rotate * translation * Camera->GetViewMatrix() * Camera->GetProjMatrix());
	CBufferVS.Update(&wvp, sizeof(Matrix));
	D3DEngine::Instance().DrawIndexed(6U, 0U, 0, eTriangleList);

	/// Draw overlay windows
	float drawOrder[3] = { 0.8f, 0.3f, -0.2f };
	for (uint32_t i = 0U; i < 3U; ++i)
	{
		translation = Matrix::Translation(-0.5f * ((i + 1) % 2 == 0 ? 1.0f : 0.0f), drawOrder[i], -0.51f);
		wvp = Matrix::Transpose(Camera->GetWorldMatrix() * rotate * translation * Camera->GetViewMatrix() * Camera->GetProjMatrix());
		CBufferVS.Update(&wvp, sizeof(Matrix));
		D3DEngine::Instance().DrawIndexed(6U, 0U, 0, eTriangleList);
	}

	ImGui::Checkbox("AlphaBlend", &bAlphaBlend);
}