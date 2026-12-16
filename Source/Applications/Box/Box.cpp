#include "Box.h"
#include "Public/ImGUI.h"

void Box::PrepareScene()
{
	BoxModel.CreateAsCube(1.0f, 1.0f, 1.0f);
	CBufferVS.CreateAsUniformBuffer(sizeof(Matrix), eGpuReadCpuWrite, nullptr);

	DiffuseTex.Create("WoodCrate01.dds");

	VS.Create("Box.shader", "VSMain");

	PS[eNone].Create("Box.shader", "PSMain");
	PS[eInversion].Create("Box.shader", "PSMain_Inversion");
	PS[eGrayscale].Create("Box.shader", "PSMain_Grayscale");
	PS[eSharpen].Create("Box.shader", "PSMain_Sharpen");
	PS[eBlur].Create("Box.shader", "PSMain_Blur");
	PS[eEdgeDetection].Create("Box.shader", "PSMain_EdgeDetection");

	AutoFocus(BoxModel, 2.0f);
}

void Box::RenderScene()
{
	REngine::Instance().ResetDefaultRenderSurfaces();

	if (bWireframe)
	{
		REngine::Instance().SetRasterizerState(RStaticState::Wireframe);
	}

	REngine::Instance().SetViewport(RViewport(0.0f, 0.0f, (float)WindowSize.first, (float)WindowSize.second));

	REngine::Instance().SetVertexShader(VS);
	REngine::Instance().SetPixelShader(PS[Effect]);

	Matrix wvp = Matrix::Transpose(Camera.GetWVPMatrix());
	CBufferVS.Update(&wvp, sizeof(Matrix));
	REngine::Instance().SetUniformBuffer(CBufferVS, 0U, eVertexShader);

	REngine::Instance().SetShaderResourceView(DiffuseTex, 0U, ePixelShader);
	REngine::Instance().SetSamplerState(RStaticState::LinearSampler, 0U, ePixelShader);

	BoxModel.Draw(Camera);

	ImGui::Combo("SpecialEffect", &Effect, "None\0Inversion\0Grayscale\0Sharpen\0Blur\0EdgeDetection");
	ImGui::Checkbox("VSync", &bVSync);
	ImGui::Checkbox("Wireframe", &bWireframe);
	ImGui::Text("\n%.2f FPS", FPS);
}
