#include "ParticleSystem.h"

#include "Camera.h"

extern D3DGraphic* g_Renderer;

struct ConstantsBuffer
{
	Vec3 EmitPos = { 0.0f, 0.0f, 0.0f };
	float ElapseTime = 0.0f;

	Vec3 EmitDir = { 0.0f, 1.0f, 0.0f };
	float TotalTime = 0.0f;

	Vec4 EyePos = { 0.0f, 0.0f, 0.0f, 0.0f };

	Matrix VP;
};

static ConstantsBuffer s_CBuffer;

void ParticleSystem::Init()
{
	assert(g_Renderer);

	if (bInited)
	{
		return;
	}

	static const char *const s_TexNames[eTypeCount] =
	{
		"flare.dds",
		"raindrop.dds"
	};

	static const char *const s_ShaderNames[eTypeCount] =
	{
		"ParticleFire.hlsl",
		"ParticleRain.hlsl"
	};

	static uint32_t s_MaxParticleCount[eTypeCount] = 
	{
		500U, 
		10000U
	};

	g_Renderer->CreateRandomTexture1D(Res.SRVRandomTex);

	g_Renderer->CreateConstantBuffer(Res.CBuf, sizeof(ConstantsBuffer), D3D11_USAGE_DYNAMIC,
		nullptr, D3D11_CPU_ACCESS_WRITE);

	static ParticleVertex v;
	g_Renderer->CreateVertexBuffer(Res.VBSrc, sizeof(ParticleVertex), D3D11_USAGE_DEFAULT, &v);

	const D3D11_INPUT_ELEMENT_DESC layout[] =
	{
		{ "Position",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0,  0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "Velocity",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "Size",       0, DXGI_FORMAT_R32G32_FLOAT,    0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "ElapseTime", 0, DXGI_FORMAT_R32_FLOAT,       0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0 },
		{ "Type",       0, DXGI_FORMAT_R32_UINT,        0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0 },
	};
	g_Renderer->CreateVertexShaderAndInputLayout(Res.VSStreamOut[eFire], Res.InputLayout, 
		layout, ARRAYSIZE(layout), s_ShaderNames[eFire], "VSStreamOut");
	g_Renderer->CreateVertexShader(Res.VSStreamOut[eRain], s_ShaderNames[eRain], "VSStreamOut");

	for (uint32_t i = 0U; i < eTypeCount; ++i)
	{
		g_Renderer->CreateShaderResourceView(Res.SRVTextures[i], s_TexNames[i]);

		g_Renderer->CreateVertexShader(Res.VSDraw[i], s_ShaderNames[i], "VSDraw");

		g_Renderer->CreateGeometryShader(Res.GSStreamOut[i], s_ShaderNames[i], "GSStreamOut");
		g_Renderer->CreateGeometryShader(Res.GSDraw[i], s_ShaderNames[i], "GSDraw");

		g_Renderer->CreatePixelShader(Res.PixelShaders[i], s_ShaderNames[i], "PSMain");

		g_Renderer->CreateVertexBuffer(Res.VBDraw[i], sizeof(ParticleVertex) * s_MaxParticleCount[i],
			D3D11_USAGE_DEFAULT, nullptr, 0U, D3D11_BIND_STREAM_OUTPUT);
		g_Renderer->CreateVertexBuffer(Res.VBStreamOut[i], sizeof(ParticleVertex) * s_MaxParticleCount[i],
			D3D11_USAGE_DEFAULT, nullptr, 0U, D3D11_BIND_STREAM_OUTPUT);
	}

	g_Renderer->CreateRasterizerState(Res.Wireframe, D3D11_FILL_WIREFRAME);

	g_Renderer->CreateRasterizerState(Res.NullCulling, D3D11_FILL_SOLID, D3D11_CULL_NONE);

	//D3D11_BLEND_DESC blendDesc{ 0 };
	//blendDesc.AlphaToCoverageEnable = true;
	//blendDesc.IndependentBlendEnable = false;
	//blendDesc.RenderTarget[0].BlendEnable = false;
	//blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
	//g_Renderer->CreateBlendState(Res.AlphaToCoverage, &blendDesc);
	g_Renderer->CreateBlendState(Res.AlphaToCoverage,
		false,
		true,
		D3D11_BLEND_ZERO,
		D3D11_BLEND_ZERO,
		D3D11_BLEND_OP_ADD,
		D3D11_BLEND_ZERO,
		D3D11_BLEND_ZERO,
		D3D11_BLEND_OP_ADD,
		D3D11_COLOR_WRITE_ENABLE_ALL
		);

	g_Renderer->CreateBlendState(Res.Transparent,
		true,
		false,
		D3D11_BLEND_SRC_ALPHA,
		D3D11_BLEND_INV_SRC_ALPHA,
		D3D11_BLEND_OP_ADD,
		D3D11_BLEND_ONE,
		D3D11_BLEND_ZERO,
		D3D11_BLEND_OP_ADD,
		D3D11_COLOR_WRITE_ENABLE_ALL);

	g_Renderer->CreateBlendState(Res.AdditiveBlending,
		true,
		false,
		D3D11_BLEND_SRC_ALPHA,
		D3D11_BLEND_ONE,
		D3D11_BLEND_OP_ADD,
		D3D11_BLEND_ZERO,
		D3D11_BLEND_ZERO,
		D3D11_BLEND_OP_ADD,
		D3D11_COLOR_WRITE_ENABLE_ALL);

	g_Renderer->CreateSamplerState(Res.SamplerLinear, D3D11_FILTER_MIN_MAG_MIP_LINEAR, D3D11_TEXTURE_ADDRESS_WRAP);

	D3D11_DEPTH_STENCIL_DESC depthStencilDesc{ 0 };
	depthStencilDesc.DepthEnable = false;
	depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	g_Renderer->CreateDepthStencilState(Res.DisableDepth, &depthStencilDesc);

	depthStencilDesc.DepthEnable = true;
	depthStencilDesc.DepthFunc = D3D11_COMPARISON_ALWAYS;
	g_Renderer->CreateDepthStencilState(Res.NoDepthWrites, &depthStencilDesc);

	bInited = true;
}

void ParticleSystem::Draw(const Camera &cam)
{
	static bool s_bFirstDraw = true;

	if (bWireframe)
	{
		g_Renderer->SetRasterizerState(Res.Wireframe);
	}

	s_CBuffer.EyePos = cam.GetEyePos();
	if (eFire == Type)
	{
		s_CBuffer.EmitPos = { 0.0f, 1.0f, 120.0f };
	}
	else if (eRain == Type)
	{
		memcpy(&s_CBuffer.EmitPos, &s_CBuffer.EyePos, sizeof(Vec3));
	}
	Matrix vp = cam.GetViewMatrix() * cam.GetProjMatrix();
	s_CBuffer.VP = vp.Transpose();

	g_Renderer->UpdateBuffer(Res.CBuf, &s_CBuffer, sizeof(ConstantsBuffer));

	g_Renderer->SetInputLayout(Res.InputLayout);

	if (s_bFirstDraw)
	{
		g_Renderer->SetVertexBuffer(Res.VBSrc, sizeof(ParticleVertex), 0U);
	}
	else
	{
		g_Renderer->SetVertexBuffer(Res.VBDraw[Type], sizeof(ParticleVertex), 0U);
	}

	static Ref<ID3D11PixelShader> NullPS;
	g_Renderer->SetVertexShader(Res.VSStreamOut[Type]);
	g_Renderer->SetGeometryShader(Res.GSStreamOut[Type]);
	g_Renderer->SetPixelShader(NullPS);

	g_Renderer->SetShaderResource(Res.SRVRandomTex, 0U, D3DGraphic::eGeometryShader);
	g_Renderer->SetShaderResource(Res.SRVTextures[Type], 0U, D3DGraphic::ePixelShader);

	g_Renderer->SetSamplerStates(Res.SamplerLinear, 0U, D3DGraphic::eGeometryShader);
	g_Renderer->SetSamplerStates(Res.SamplerLinear, 0U, D3DGraphic::ePixelShader);

	g_Renderer->SetStreamOut(Res.VBStreamOut[Type]);

	if (eFire == Type)
	{
		g_Renderer->SetDepthStencilState(Res.DisableDepth, 0U);
	}

	if (s_bFirstDraw)
	{
		g_Renderer->Draw(1U, 0U, D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);
		s_bFirstDraw = false;
	}
	else
	{
		g_Renderer->DrawAuto(D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);
	}

	g_Renderer->SetVertexShader(Res.VSDraw[Type]);
	g_Renderer->SetGeometryShader(Res.GSDraw[Type]);
	g_Renderer->SetPixelShader(Res.PixelShaders[Type]);

	static Ref<ID3D11Buffer> s_NullBuffer;
	g_Renderer->SetStreamOut(s_NullBuffer);

	std::swap(Res.VBDraw[Type], Res.VBStreamOut[Type]);

	if (eFire == Type)
	{
		g_Renderer->SetBlendState(Res.AdditiveBlending, Vec4(0.0f, 0.0f, 0.0f, 0.0f), 0xffffffff);
		g_Renderer->SetDepthStencilState(Res.NoDepthWrites, 0U);
	}

	g_Renderer->SetVertexBuffer(Res.VBDraw[Type], sizeof(ParticleVertex), 0U);

	g_Renderer->DrawAuto(D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);
}

void ParticleSystem::Update(float elapseTime, float totalTime)
{
	s_CBuffer.ElapseTime = elapseTime;
	s_CBuffer.TotalTime = totalTime;
}
