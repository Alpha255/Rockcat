#include "LightController.h"
#include "D3DGeometryBuffer.h"

void LightController::Init()
{
	NoDepthWriteLessStencilMask.Create(
		true, eDepthMaskZero, eRComparisonFunc::eLess,
		true, eStencilDefaultReadMask, eStencilDefaultWriteMask,
		eRStencilOp::eKeep, eRStencilOp::eKeep, eRStencilOp::eKeep, eRComparisonFunc::eEqual,
		eRStencilOp::eKeep, eRStencilOp::eKeep, eRStencilOp::eKeep, eRComparisonFunc::eEqual);

	VertexShader.Create("DeferredShading\\Lighting.hlsl", "VSMain");
	PixelShader[eDirectionalLight].Create("DeferredShading\\Lighting.hlsl", "PSMain");

	CBufferPS.CreateAsUniformBuffer(sizeof(ConstantBufferPS), eGpuReadCpuWrite);

	Vec4 ambientLowerClr = { 0.1f, 0.2f, 0.1f, 1.0f };
	Vec4 ambientUpperClr = { 0.1f, 0.2f, 0.2f, 1.0f };
	CBufferPSLighting.AmbientLowerClr = ambientLowerClr;
	CBufferPSLighting.AmbientRange = ambientUpperClr - ambientLowerClr;
	CBufferPSLighting.DirLight.Diffuse = Vec4(0.85f, 0.8f, 0.5f, 0.0f);
	CBufferPSLighting.DirLight.Direction = Vec4(1.0f, -1.0f, 1.0f, 0.0f);
	CBufferPSLighting.DirLight.Specular = Vec3(0.25f, 0.25f, 0.25f);
	CBufferPSLighting.DirLight.SpecularIntensity = 250.0f;

	CBufferPSLighting.PointLights[0].Position = Vec3(25.0f, 13.0f, 14.4f);
	CBufferPSLighting.PointLights[0].Diffuse = Vec4(1.25f, 0.0f, 0.0f, 1.0f);
	CBufferPSLighting.PointLights[0].Range = 25.0f;
	CBufferPSLighting.PointLights[0].Specular = Vec3(0.25f, 0.25f, 0.25f);
	CBufferPSLighting.PointLights[0].SpecularIntensity = 250.0f;

	CBufferPSLighting.PointLights[1].Position = Vec3(-25.0f, 13.0f, 14.4f);
	CBufferPSLighting.PointLights[1].Diffuse = Vec4(0.0f, 1.25f, 0.0f, 1.0f);
	CBufferPSLighting.PointLights[1].Range = 25.0f;
	CBufferPSLighting.PointLights[1].Specular = Vec3(0.25f, 0.25f, 0.25f);
	CBufferPSLighting.PointLights[1].SpecularIntensity = 250.0f;

	CBufferPSLighting.PointLights[2].Position = Vec3(0.0f, 13.0f, -28.9f);
	CBufferPSLighting.PointLights[2].Diffuse = Vec4(0.0f, 0.0f, 1.25f, 1.0f);
	CBufferPSLighting.PointLights[2].Range = 25.0f;
	CBufferPSLighting.PointLights[2].Specular = Vec3(0.25f, 0.25f, 0.25f);
	CBufferPSLighting.PointLights[2].SpecularIntensity = 250.0f;

	Inited = true;
}

Vec4 LightController::GetLightSpecular(eLightType type) const
{
	assert(Inited);

	Vec4 specular;
	switch (type)
	{
	case ePointLight:
		specular = Vec4(CBufferPSLighting.PointLights[0].Specular.x, CBufferPSLighting.PointLights[0].Specular.y,
			CBufferPSLighting.PointLights[0].Specular.z, CBufferPSLighting.PointLights[0].SpecularIntensity);
		break;
	case eDirectionalLight:
		specular = Vec4(CBufferPSLighting.DirLight.Specular.x, CBufferPSLighting.DirLight.Specular.y,
			CBufferPSLighting.DirLight.Specular.z, CBufferPSLighting.DirLight.SpecularIntensity);
		break;
	case eSpotLight:
		break;
	case eCapsuleLight:
		break;
	}

	return specular;
}

void LightController::PointLighting(const D3DGeometryBuffer &GBuffer, const Vec4 &camPerspective, const Matrix &camViewMatrix)
{
	/// Compared to the directional light, point lights may only cover parts of the screen.
	/// In addition, it may be partially or fully occluded by the scene as viewed when generating the GBuffer.
	/// Fortunately, all we need to represent the light source volume is to render the front of a
	/// sphere located at the point light's center position and scale to its range
}

void LightController::DirectionalLighting(const D3DGeometryBuffer &GBuffer, const Vec4 &camPerspective, const Matrix &camViewMatrix)
{
	REngine::Instance().SetDepthStencilState(NoDepthWriteLessStencilMask, 0x01U);

	REngine::Instance().SetVertexShader(VertexShader);
	REngine::Instance().SetPixelShader(PixelShader[eDirectionalLight]);

	RInputLayout EmptyLayout;
	REngine::Instance().SetInputLayout(EmptyLayout);

	RBuffer EmptyBuffer;
	REngine::Instance().SetVertexBuffer(EmptyBuffer, 0U, 0U, 0U);

	CBufferPSLighting.PerspectiveValue = camPerspective;
	CBufferPSLighting.ViewMatirxInvese = Matrix::InverseTranspose(camViewMatrix);
	CBufferPS.Update(&CBufferPSLighting, sizeof(ConstantBufferPS));
	REngine::Instance().SetUniformBuffer(CBufferPS, 0U, ePixelShader);

	for (uint32_t i = 0U; i < D3DGeometryBuffer::eBufferTypeCount; ++i)
	{
		REngine::Instance().SetShaderResourceView(GBuffer.GetShaderResourceView((D3DGeometryBuffer::eBufferType)i), i, ePixelShader);
	}

	REngine::Instance().SetSamplerState(RStaticState::LinearSampler, 0U, ePixelShader);

	REngine::Instance().Draw(4U, 0U, eTriangleStrip);
}

void LightController::SpotLighting(const D3DGeometryBuffer &GBuffer, const Vec4 &camPerspective, const Matrix &camViewMatrix)
{
}

void LightController::CapsuleLighting(const D3DGeometryBuffer &GBuffer, const Vec4 &camPerspective, const Matrix &camViewMatrix)
{
}
