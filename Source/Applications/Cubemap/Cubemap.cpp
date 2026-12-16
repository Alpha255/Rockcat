#include "Cubemap.h"
#include "Camera.h"
#include "D3DLighting.h"
#include "D3DEngine.h"
#include "D3DTexture.h"

struct ConstantBufferVS
{
	Matrix World;
	Matrix WorldInverse;
	Matrix WVP;
};

struct ConstantBufferPS
{
	Vec4 EyePos;

	DirectionalLight Light;
	Material::RawMaterial Mat;

	ConstantBufferPS()
	{
		Light.Diffuse = Vec4(0.5f, 0.5f, 0.5f, 1.0f);
		Light.Specular = Vec3(0.5f, 0.5f, 0.5f);
		Light.Direction = Vec4(0.57735f, -0.57735f, 0.57735f, 0.0f);
	}
};

void AppCubemap::InitCubemapCameras(float cx, float cy, float cz)
{
	Vec3 worldCenter = Vec3(cx, cy, cz);

	Vec3 lookAts[6] =
	{
		Vec3(cx + 1.0f, cy, cz), /// +X
		Vec3(cx - 1.0f, cy, cz), /// -X
		Vec3(cx, cy + 1.0f, cz), /// +Y
		Vec3(cx, cy - 1.0f, cz), /// -Y
		Vec3(cx, cy, cz + 1.0f), /// +Z
		Vec3(cx, cy, cz - 1.0f), /// -Z
	};

	Vec3 upDirs[6] =
	{
		Vec3(0.0f, 1.0f,  0.0f), /// +X
		Vec3(0.0f, 1.0f,  0.0f), /// -X
		Vec3(0.0f, 0.0f, -1.0f), /// +Y
		Vec3(0.0f, 0.0f,  1.0f), /// -Y
		Vec3(0.0f, 1.0f,  0.0f), /// +Z
		Vec3(0.0f, 1.0f,  0.0f), /// -Z
	};

	for (uint32_t i = 0U; i < 6U; ++i)
	{
		CubemapCamera[i].SetViewParams(worldCenter, lookAts[i], upDirs[i]);
		CubemapCamera[i].SetProjParams(Math::XM_PIDIV2, 1.0f, 0.1f, 1000.0f);
	}
}

void AppCubemap::Initialize()
{
	SkyBox.Create("sunsetcube1024.dds", 5000.0f);

	CubeMesh.CreateAsCube(3.0f);
	DiffuseTexCube.Create("WoodCrate01.dds");
	DiffuseTexSphere.Create("wood.dds");

	SphereMesh.CreateAsGeoSphere(1.0f, 4U);

	VertexShader.Create("Cubemap.hlsl", "VSMain");
	PixelShader.Create("Cubemap.hlsl", "PSMain");

	CBufferVS.CreateAsConstantBuffer(sizeof(ConstantBufferVS), D3DBuffer::eGpuReadCpuWrite, nullptr);
	CBufferPS.CreateAsConstantBuffer(sizeof(ConstantBufferPS), D3DBuffer::eGpuReadCpuWrite, nullptr);

	InitCubemapCameras(0.0f, 2.0f, 0.0f);

	const uint32_t CubemapSize = 1024U;
	D3DTexture2D cubemapTex;
	cubemapTex.Create(eRGBA8_UNorm, CubemapSize, CubemapSize, D3DBuffer::eBindAsRenderTarget | D3DBuffer::eBindAsShaderResource, 
		0U, 6U, 0U, D3DBuffer::eMiscGenerateMips | D3DBuffer::eMiscCubemap);
	CubeMap.CreateAsTexture(D3DView::eTextureCube, cubemapTex, eRGBA8_UNorm, 0U, 1U);

	for (uint32_t i = 0U; i < 6U; ++i)
	{
		CubemapRTV[i].CreateAsTextureArray(D3DView::eTexture2DArray, cubemapTex, eRGBA8_UNorm, 0U, i, 1U);
	}

	CubemapDSV.Create(eD32_Float, CubemapSize, CubemapSize);

	CubemapViewport = { 0.0f, 0.0f, (float)CubemapSize, (float)CubemapSize, 0.0f, 1.0f };
	
	MatrialCube.Set(Material::eDiffuse, "WoodCrate01.dds");
	MatrialCube.Set(Material::eSpecular, Vec4(0.8f, 0.8f, 0.8f, 1.0f));

	MatrialSphere.Set(Material::eDiffuse, "stone.dds");
	MatrialSphere.Set(Material::eSpecular, Vec4(0.8f, 0.8f, 0.8f, 16.0f));
	MatrialSphere.Set(Material::eReflection, Vec4(0.8f, 0.8f, 0.8f, 1.0f));

	Camera->Translation(0.0f, 2.0f, -15.0f);
}

void AppCubemap::DrawClutter(const Camera &cam, bool isGenCubemap)
{
	ConstantBufferVS CBufferVS;
	ConstantBufferPS CBufferPS;

	D3DEngine::Instance().SetVertexShader(VertexShader);
	D3DEngine::Instance().SetPixelShader(PixelShader);

	D3DEngine::Instance().SetConstantBuffer(this->CBufferVS, 0U, D3DShader::eVertexShader);
	D3DEngine::Instance().SetConstantBuffer(this->CBufferPS, 0U, D3DShader::ePixelShader);

	/// Draw Cube
	Matrix translation = Matrix::Translation(0.0f, -2.0f, 10.0f);
	Matrix world = cam.GetWorldMatrix() * translation;
	CBufferVS.World = Matrix::Transpose(world);
	CBufferVS.WorldInverse = Matrix::Inverse(world);
	CBufferVS.WVP = Matrix::Transpose(world * cam.GetViewMatrix() * cam.GetProjMatrix());
	this->CBufferVS.Update(&CBufferVS, sizeof(ConstantBufferVS));

	CBufferPS.EyePos = cam.GetEyePos();
	CBufferPS.Mat = MatrialCube.RawValue;
	this->CBufferPS.Update(&CBufferPS, sizeof(ConstantBufferPS));

	D3DShaderResourceView NoneSRV;
	CubeMesh.Bind(&MatrialCube);
	D3DEngine::Instance().SetShaderResourceView(NoneSRV, 1U, D3DShader::ePixelShader);
	D3DEngine::Instance().DrawIndexed(CubeMesh.IndexCount, 0U, 0, eTriangleList);

	/// Draw Sphere
	if (!isGenCubemap)
	{
		translation = Matrix::Translation(0.0f, 1.0f, 10.0f);
		world = cam.GetWorldMatrix() * translation;
		CBufferVS.World = Matrix::Transpose(world);
		CBufferVS.WorldInverse = Matrix::Inverse(world);
		CBufferVS.WVP = Matrix::Transpose(world * cam.GetViewMatrix() * cam.GetProjMatrix());
		this->CBufferVS.Update(&CBufferVS, sizeof(ConstantBufferVS));

		CBufferPS.Mat = MatrialSphere.RawValue;
		this->CBufferPS.Update(&CBufferPS, sizeof(ConstantBufferPS));

		SphereMesh.Bind(&MatrialSphere);
		D3DEngine::Instance().SetShaderResourceView(CubeMap, 1U, D3DShader::ePixelShader);
		D3DEngine::Instance().DrawIndexed(SphereMesh.IndexCount, 0U, 0, eTriangleList);
	}

	/// Draw Sky Box
	SkyBox.Draw(cam);
}

void AppCubemap::RenderScene()
{
	/// Draw Dynamic Cubemap
	D3DEngine::Instance().SetViewport(CubemapViewport, 0U);
	D3DEngine::Instance().SetDepthStencilView(CubemapDSV);
	for (uint32_t i = 0U; i < 6U; ++i)
	{
		D3DEngine::Instance().SetRenderTargetView(CubemapRTV[i], 0U);

		D3DEngine::Instance().ClearRenderTargetView(CubemapRTV[i], Color::Silver);
		D3DEngine::Instance().ClearDepthStencilView(CubemapDSV, D3DDepthStencilView::eDepthStencil, 1.0f, 0U);

		DrawClutter(CubemapCamera[i], true);
	}

	/// Draw Scene
	D3DEngine::Instance().ResetDefaultRenderSurfaces();
	D3DEngine::Instance().SetViewport(D3DViewport(0.0f, 0.0f, (float)Width, (float)Height));
	DrawClutter(*Camera, false);

	SkyBox.Draw(*Camera);
}