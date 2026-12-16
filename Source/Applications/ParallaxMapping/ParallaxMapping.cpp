#include "ParallaxMapping.h"
#include "Camera.h"
#include "D3DEngine.h"
#include "ImGUI.h"
#include "D3DLighting.h"

/// https://cgcookie.com/2017/06/15/normal-vs-displacement-mapping-why-games-use-normals/
/// https://msdn.microsoft.com/en-us/library/windows/desktop/ff476340(v=vs.85).aspx

struct ConstantBufferVS
{
	Matrix World;
	Matrix WorldInverse;
	Matrix WVP;
	Matrix VP;
	Matrix UVTransform;

	Vec4 EyePos;
	Vec4 LightDir;

	float MinTessFactor = 1.0f;
	float MaxTessFactor = 5.0f;
	float MinTessDistance = 1.0f;
	float MaxTessDistance = 25.0f;
};

struct ConstantBufferPS
{
	Vec3 EyePos;
	float HeightScale = 0.01f;

	DirectionalLight DirLight;
	Material::RawMaterial RawMat;

	ConstantBufferPS()
	{
		DirLight.Diffuse = Vec4(1.0f, 1.0f, 1.0f, 0.0f);
		DirLight.Direction = Vec4(1.0f, 1.0f, 5.0f, 0.0f);
		DirLight.SpecularIntensity = 64.0f;
	}
};

ConstantBufferVS g_CBufferVS;
ConstantBufferPS g_CBufferPS;

void AppParallaxMapping::Initialize()
{
	Floor.CreateAsQuad(8.0f);

	///HeightMap.Create("StoneFloor_Heightmap.dds");
	HeightMap.Create("bricks2_disp.dds");

	FloorMaterial.Set(Material::eDiffuse, "bricks2.dds");
	FloorMaterial.Set(Material::eSpecular, Vec4(1.0f, 1.0f, 1.0f, 0.0f));
	FloorMaterial.Set(Material::eNormal, "bricks2_normal.dds");
	///FloorMaterial.Set(Material::eDiffuse, "StoneFloor_Diffuse.dds");
	///FloorMaterial.Set(Material::eSpecular, "StoneFloor_Specular.dds");
	///FloorMaterial.Set(Material::eNormal, "StoneFloor_Normal.dds");

	CBufferVS.CreateAsConstantBuffer(sizeof(ConstantBufferVS), D3DBuffer::eGpuReadCpuWrite);
	CBufferPS.CreateAsConstantBuffer(sizeof(ConstantBufferPS), D3DBuffer::eGpuReadCpuWrite);

	VertexShader.Create("ParallaxMapping.hlsl", "VSMain");
	VSDisplacementMapping.Create("ParallaxMapping.hlsl", "VSMain_DisplacementMapping");

	HullShader.Create("ParallaxMapping.hlsl", "HSMain");
	DomainShader.Create("ParallaxMapping.hlsl", "DSMain");

	PixelShader[eNormalMapping].Create("ParallaxMapping.hlsl", "PSMain_NormalMapping");
	PixelShader[ePOMLearningOpenGL].Create("ParallaxMapping.hlsl", "PSMain_POMLearningOpenGL");
	PixelShader[eParallaxOcclusionMappingInACL].Create("ParallaxMapping.hlsl", "PSMain_ParallaxOcclusionMappingInACL");
	PixelShader[eParallaxMappingWithOffsetLimit].Create("ParallaxMapping.hlsl", "PSMain_ParallaxMappingWithOffsetLimit");
	PixelShader[eParallaxOcclusionMapping].Create("ParallaxMapping.hlsl", "PSMain_ParallaxOcclusionMapping");
	PixelShader[eDisplacementMapping].Create("ParallaxMapping.hlsl", "PSMain_DisplacementMapping");
}

void AppParallaxMapping::RenderScene()
{
	D3DEngine::Instance().ResetDefaultRenderSurfaces();
	D3DEngine::Instance().SetViewport(D3DViewport(0.0f, 0.0f, (float)Width, (float)Height));

	D3DEngine::Instance().SetPixelShader(PixelShader[MappingType]);

	Floor.Bind(&FloorMaterial);
	D3DEngine::Instance().SetShaderResourceView(HeightMap, 2U, D3DShader::ePixelShader);

	Vec4 eyePos = Camera->GetEyePos();
	g_CBufferPS.EyePos = Vec3(eyePos.x, eyePos.y, eyePos.z);
	g_CBufferPS.RawMat = FloorMaterial.RawValue;
	CBufferPS.Update(&g_CBufferPS, sizeof(ConstantBufferPS));
	D3DEngine::Instance().SetConstantBuffer(CBufferPS, 0U, D3DShader::ePixelShader);

	g_CBufferVS.EyePos = eyePos;
	g_CBufferVS.World = Matrix::Transpose(Camera->GetWorldMatrix());
	g_CBufferVS.WorldInverse = Matrix::InverseTranspose(Camera->GetWorldMatrix());
	g_CBufferVS.WVP = Matrix::Transpose(Camera->GetWVPMatrix());
	g_CBufferVS.VP = Matrix::Transpose(Camera->GetViewMatrix() * Camera->GetProjMatrix());
	g_CBufferVS.UVTransform = Matrix::Transpose(Matrix::Scaling(1.0f));
	g_CBufferVS.LightDir = g_CBufferPS.DirLight.Direction;
	CBufferVS.Update(&g_CBufferVS, sizeof(ConstantBufferVS));
	D3DEngine::Instance().SetConstantBuffer(CBufferVS, 0U, D3DShader::eVertexShader);

	ePrimitiveTopology ePT = eTriangleList;
	if (eDisplacementMapping == MappingType)
	{
		ePT = eControlPointPatchList3;
		D3DEngine::Instance().SetVertexShader(VSDisplacementMapping);

		D3DEngine::Instance().SetHullShader(HullShader);
		D3DEngine::Instance().SetDomainShader(DomainShader);

		D3DEngine::Instance().SetConstantBuffer(CBufferVS, 0U, D3DShader::eDomainShader);
		D3DEngine::Instance().SetSamplerState(D3DStaticState::LinearSampler, 0U, D3DShader::eDomainShader);
		D3DEngine::Instance().SetShaderResourceView(HeightMap, 0U, D3DShader::eDomainShader);
	}
	else
	{
		ePT = eTriangleList;
		D3DEngine::Instance().SetVertexShader(VertexShader);
	}

	if (Wireframe)
	{
		D3DEngine::Instance().SetRasterizerState(D3DStaticState::WireframeNoneCulling);
	}
	else
	{
		D3DEngine::Instance().SetRasterizerState(D3DStaticState::SolidNoneCulling);
	}

	D3DEngine::Instance().DrawIndexed(Floor.IndexCount, 0U, 0, ePT);

	///Vec3 pos(-g_CBufferPS.DirLight.Direction.x, -g_CBufferPS.DirLight.Direction.y, -g_CBufferPS.DirLight.Direction.z);
	///Light::DebugDisplay(pos, Light::ePoint, *Camera);

	static D3DHullShader EmptyHullShader;
	static D3DDomainShader EmptyDomainShader;
	D3DEngine::Instance().SetHullShader(EmptyHullShader);
	D3DEngine::Instance().SetDomainShader(EmptyDomainShader);

	if (MappingType > eNormalMapping)
	{
		ImGui::SliderFloat("HeightScale", &g_CBufferPS.HeightScale, 0.0f, 0.2f);
	}

	///D3DEngine::Instance().DrawTextInPos("RenderTextTest", 0U, 0U, 1U);

	ImGui::Text("%.2f FPS", FPS);
	ImGui::Combo("MappingType", &MappingType, 
		"NormalMapping\0"
		"POMLearningOpenGL\0"
		"ParallaxOcclusionMappingInACL\0"
		"ParallaxMappingWithOffsetLimit\0"
		"ParallaxOcclusionMapping\0"
		"DisplacementMapping");
	ImGui::Checkbox("Wireframe", &Wireframe);
	///ImGui::SliderFloat3("LightDir", (float *)&g_CBufferPS.DirLight.Direction, -10.0f, 10.0f);
}
