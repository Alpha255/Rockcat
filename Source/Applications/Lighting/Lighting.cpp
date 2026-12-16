#include "Lighting.h"
#include "Camera.h"
#include "D3DEngine.h"
#include "D3DLighting.h"
#include "ImGUI.h"

struct ConstantBufferVS
{
	Matrix World;
	Matrix WorldInverse;
	Matrix WVP;

	Vec4 EyePos;

	DirectionalLight Light;

	Material::RawMaterial Mat;

	ConstantBufferVS()
	{
		World.Identity();
		WorldInverse.Identity();
		WVP.Identity();

		Light.Direction = Vec4(0.5f, -0.5f, 0.5f, 0.0f);
	}
};

struct ConstantBufferPS
{
	Vec4 EyePos;

	DirectionalLight Light;

	Material::RawMaterial Mat;

	ConstantBufferPS()
	{
		Light.Direction = Vec4(1.0f, -1.0f, 1.0f, 0.0f);
		Light.SpecularIntensity = 16.0f;
	}
};

void AppLighting::Initialize()
{
	FlatSphere.CreateAsFlatGeoSphere(0.5f, 2U);
	Sphere.CreateAsGeoSphere(0.5f, 2U);

	CBufferVS.CreateAsConstantBuffer(sizeof(ConstantBufferVS), D3DBuffer::eGpuReadCpuWrite);
	CBufferPS.CreateAsConstantBuffer(sizeof(ConstantBufferPS), D3DBuffer::eGpuReadCpuWrite);

	const char *pEntry[eShadingModeCount] = 
	{
		"Flat",
		"Gouraud",
		"Phong",
		"BlinnPhong"
	};

	for (uint32_t i = 0U; i < eShadingModeCount; ++i)
	{
		std::string vsEntry("VSMain");
		std::string psEntry("PSMain");
		vsEntry += pEntry[i];
		psEntry += pEntry[i];

		VertexShader[i].Create("Lighting.hlsl", vsEntry.c_str());
		PixelShader[i].Create("Lighting.hlsl", psEntry.c_str());
	}

	SphereMaterial.Set(Material::eDiffuse, Vec4(1.0f, 1.0f, 1.0f, 1.0f));
	SphereMaterial.Set(Material::eSpecular, Vec4(1.0f, 1.0f, 1.0f, 1.0f));

	Camera->SetViewRadius(2.5f);
}

void AppLighting::RenderScene()
{
	D3DEngine::Instance().ResetDefaultRenderSurfaces();
	D3DEngine::Instance().SetViewport(D3DViewport(0.0f, 0.0f, (float)Width, (float)Height));

	D3DEngine::Instance().SetVertexShader(VertexShader[ShadingMode]);
	D3DEngine::Instance().SetPixelShader(PixelShader[ShadingMode]);

	ConstantBufferVS CBufferVS;
	Matrix world = Camera->GetWorldMatrix();
	CBufferVS.World = Matrix::Transpose(world);
	CBufferVS.WorldInverse = Matrix::InverseTranspose(world);
	CBufferVS.WVP = Matrix::Transpose(Camera->GetWVPMatrix());
	CBufferVS.EyePos = Camera->GetEyePos();
	CBufferVS.Mat = SphereMaterial.RawValue;
	this->CBufferVS.Update(&CBufferVS, sizeof(ConstantBufferVS));
	D3DEngine::Instance().SetConstantBuffer(this->CBufferVS, 0U, D3DShader::eVertexShader);
	
	ConstantBufferPS CBufferPS;
	CBufferPS.EyePos = Camera->GetEyePos();
	CBufferPS.Mat = SphereMaterial.RawValue;
	this->CBufferPS.Update(&CBufferPS, sizeof(ConstantBufferPS));
	D3DEngine::Instance().SetConstantBuffer(this->CBufferPS, 0U, D3DShader::ePixelShader);

	if (eFlat == ShadingMode)
	{
		FlatSphere.Draw(&SphereMaterial);
	}
	else
	{
		Sphere.Draw(&SphereMaterial);
	}

	ImGui::Combo("ShadingType", (int32_t*)&ShadingMode, "Flat\0Gouraud\0Phong\0BlinnPhong");
}