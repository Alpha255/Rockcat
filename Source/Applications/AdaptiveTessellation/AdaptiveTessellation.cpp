#include "AdaptiveTessellation.h"

#include "D3DGraphic.h"
#include "D3DModel.h"
#include "Camera.h"
#include "Tessellator.h"

#define SingleTriangle

extern D3DGraphic* g_Renderer;

struct D3DResource
{
	Ref<ID3D11VertexShader> VertexShader;
	Ref<ID3D11VertexShader> VertexShader_Tessed;
	Ref<ID3D11PixelShader> PixelShader;

	Ref<ID3D11Buffer> VertexBuffer;
	Ref<ID3D11Buffer> IndexBuffer;

	Ref<ID3D11InputLayout> Layout;

	Ref<ID3D11Buffer> CBVS;

	Ref<ID3D11RasterizerState> WireframeNullCulling;
};

struct ConstantsBufferVS
{
	Matrix WVP;
};

static D3DResource s_Resource;
static ConstantsBufferVS s_CBVS;
static Tessellator s_Tessellator;

void AppAdaptiveTessellation::SetupScene()
{
	assert(g_Renderer);

#ifndef SingleTriangle
	ObjMesh mesh;
	mesh.Create("AdaptiveTessellation.obj");
	const std::vector<Math::Geometry::BasicVertex> &vertices = mesh.GetVertices();
	const std::vector<uint32_t> &indices = mesh.GetIndices();
	VertexCount = (uint32_t)vertices.size();
	IndexCount = (uint32_t)indices.size();
	std::vector<Vec4> copyVertices(VertexCount);
	for (uint32_t i = 0U; i < VertexCount; ++i)
	{
		memcpy(&copyVertices.at(i), &vertices.at(i), sizeof(Vec3));
		copyVertices.at(i).w = 1.0f;
	}
#endif

	static char *const s_ShaderName = "AdaptiveTessellation.hlsl";

	D3D11_INPUT_ELEMENT_DESC layoutDesc[] =
	{
		{ "POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0,  0,  D3D11_INPUT_PER_VERTEX_DATA, 0 }
	};

	g_Renderer->CreateVertexShaderAndInputLayout(s_Resource.VertexShader, s_Resource.Layout, 
		layoutDesc, ARRAYSIZE(layoutDesc), s_ShaderName, "VS_Main");
	g_Renderer->CreateVertexShader(s_Resource.VertexShader_Tessed, s_ShaderName, "VS_Main_Tessed");
	g_Renderer->CreatePixelShader(s_Resource.PixelShader, s_ShaderName, "PS_Main");

#ifndef SingleTriangle
	g_Renderer->CreateVertexBuffer(s_Resource.VertexBuffer, VertexCount * sizeof(Vec4),
		D3D11_USAGE_IMMUTABLE, &copyVertices[0], 0U, D3D11_BIND_SHADER_RESOURCE);
	g_Renderer->CreateIndexBuffer(s_Resource.IndexBuffer, IndexCount * sizeof(uint32_t),
		D3D11_USAGE_IMMUTABLE, &indices[0]);
#else
	VertexCount = 3U;
	Vec4 v0{   0.0f,   0.0f, 0.0f, 1.0f };
	Vec4 v1{   0.0f, 100.0f, 0.0f, 1.0f };
	Vec4 v2{ 100.0f,   0.0f, 0.0f, 1.0f };
	std::vector<Vec4> vertices;
	vertices.push_back(v0);
	vertices.push_back(v1);
	vertices.push_back(v2);

	g_Renderer->CreateVertexBuffer(s_Resource.VertexBuffer, VertexCount * sizeof(Vec4),
		D3D11_USAGE_IMMUTABLE, &vertices[0], 0U, D3D11_BIND_SHADER_RESOURCE);
#endif

	g_Renderer->CreateConstantBuffer(s_Resource.CBVS, sizeof(ConstantsBufferVS), 
		D3D11_USAGE_DYNAMIC, nullptr, D3D11_CPU_ACCESS_WRITE);

	g_Renderer->CreateRasterizerState(s_Resource.WireframeNullCulling, D3D11_FILL_WIREFRAME,
		D3D11_CULL_NONE);

	g_Renderer->SetRenderTarget(g_Renderer->DefaultRenderTarget());
	g_Renderer->SetDepthStencil(g_Renderer->DefaultDepthStencil());

	D3D11_VIEWPORT vp{ 0 };
	vp.Width = (float)Width;
	vp.Height = (float)Height;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	vp.TopLeftX = vp.TopLeftY = 0.0f;
	g_Renderer->SetViewports(&vp);

	Camera->SetViewRadius(350.0f);

	s_Tessellator.Init(VertexCount, s_Resource.VertexBuffer.Ptr());

	PartitioningMode = s_Tessellator.GetPartitioningMode();
}

void AppAdaptiveTessellation::RenderScene()
{
	g_Renderer->ClearRenderTarget(g_Renderer->DefaultRenderTarget(), reinterpret_cast<const float*>(&Color::DarkBlue));
	g_Renderer->ClearDepthStencil(g_Renderer->DefaultDepthStencil(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0U);

	Matrix wvp = Camera->GetWorldMatrix() * Camera->GetViewMatrix() * Camera->GetProjMatrix();
	s_CBVS.WVP = wvp.Transpose();
	g_Renderer->UpdateBuffer(s_Resource.CBVS, &s_CBVS, sizeof(ConstantsBufferVS));

	g_Renderer->SetConstantBuffer(s_Resource.CBVS, 0U, D3DGraphic::eVertexShader);
	g_Renderer->SetPixelShader(s_Resource.PixelShader);
	g_Renderer->SetInputLayout(s_Resource.Layout);

	g_Renderer->SetRasterizerState(s_Resource.WireframeNullCulling);

	static Ref<ID3D11ShaderResourceView> s_NullSRV;
	static Ref<ID3D11Buffer> s_NullBuffer;

	if (bEnableTess && s_Tessellator.DoTessellationByEdge(*Camera))
	{
		g_Renderer->SetVertexShader(s_Resource.VertexShader_Tessed);

		g_Renderer->SetShaderResource(s_Tessellator.GetSourceVertexBufferSRV(), 0U, D3DGraphic::eVertexShader);
		g_Renderer->SetShaderResource(s_Tessellator.GetTessedVertexBufferSRV(), 1U, D3DGraphic::eVertexShader);

		g_Renderer->SetIndexBuffer(s_Tessellator.GetTessedIndexBuffer(), DXGI_FORMAT_R32_UINT, 0U);

		g_Renderer->DrawIndexed(s_Tessellator.GetTessedIndexCount(), 0U, 0, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

		g_Renderer->SetShaderResource(s_NullSRV, 0U, D3DGraphic::eVertexShader);
		g_Renderer->SetShaderResource(s_NullSRV, 1U, D3DGraphic::eVertexShader);

		g_Renderer->SetIndexBuffer(s_NullBuffer, DXGI_FORMAT_R32_UINT, 0U);
	}
	else
	{
		g_Renderer->SetVertexShader(s_Resource.VertexShader);
		g_Renderer->SetVertexBuffer(s_Resource.VertexBuffer, sizeof(Vec4), 0U);
#ifndef SingleTriangle
		g_Renderer->SetIndexBuffer(s_Resource.IndexBuffer, DXGI_FORMAT_R32_UINT);
		g_Renderer->DrawIndexed(IndexCount, 0U, 0);
#else
		g_Renderer->Draw(VertexCount, 0U);
#endif
	}

	ImGui::Checkbox("Enable Tessellation", &bEnableTess);
	ImGui::Combo("PartitioningMode", &PartitioningMode, "Integer\0Pow2\0FractionalOdd\0FractionalEven\0");

	s_Tessellator.SetPartitioningMode((Tessellator::ePartitioningMode)PartitioningMode);
}

void AppAdaptiveTessellation::ResizeWindow(uint32_t width, uint32_t height)
{
	s_Tessellator.Resize(width, height);

	Base::ResizeWindow(width, height);
}
