#include "DepthStencilTest.h"
#include "Camera.h"
#include "D3DEngine.h"
#include "D3DLighting.h"
#include "ImGUI.h"

void AppDepthStencilTest::Initialize()
{
	///   |--------------|
	///   |              |
	///   |----|----|----|
	///   |Wall|Mirr|Wall|
	///   |    | or |    |
	///   /--------------/
	///  /   Floor      /
	/// /--------------/
	RoomMesh.Create("Room.obj");
	SphereMesh.CreateAsGeoSphere(1.0f, 3U);

	FloorTex.Create("checkboard.dds");
	WallTex.Create("brick01.dds");
	MirrorTex.Create("ice.dds");
	SphereTex.Create("wood.dds");

	VertexShader.Create("DepthStencilTest.hlsl", "VSMain");
	PixelShader.Create("DepthStencilTest.hlsl", "PSMain");

	CBufferVS.CreateAsConstantBuffer(sizeof(Matrix), D3DBuffer::eGpuReadCpuWrite);
	CBufferPS.CreateAsConstantBuffer(sizeof(Vec4), D3DBuffer::eGpuReadCpuWrite);

	/// src(sr, sg, sb, sa)  dst(dr, dg, db, da)
	/// output(r, g, b) = 1 * (sr, sg, sb) + 0 * (dr, dg, db)
	/// outout(a) = 1 * sa + 0 * da
	NoColorWrite.Create(false, false, 0U, false,
		D3DState::eOne, D3DState::eZero, D3DState::eAdd,
		D3DState::eOne, D3DState::eZero, D3DState::eAdd,
		D3DState::eColorNone);

	/// src(sr, sg, sb, sa)  dst(dr, dg, db, da)
	/// output(r, g, b) = sa * (sr, sg, sb) + (1 - sa) * (dr, dg, db)
	/// output(a) = 1 * sa + 0 * da
	AlphaBlend.Create(false, false, 0U, true,
		D3DState::eSrcAlpha, D3DState::eInvSrcAlpha, D3DState::eAdd,
		D3DState::eOne, D3DState::eZero, D3DState::eAdd,
		D3DState::eColorAll);

	/// (StencilRef & StencilReadMask) -CompareFunc- (Value & StencilReadMask)
	MarkMirror.Create(true, D3DState::eDepthMaskZero, D3DState::eLess,
		true, D3DState::eStencilDefaultReadMask, D3DState::eStencilDefaultWriteMask,
		D3DState::eStencilKeep, D3DState::eStencilKeep, D3DState::eStencilReplace, D3DState::eAlways,
		D3DState::eStencilKeep, D3DState::eStencilKeep, D3DState::eStencilReplace, D3DState::eAlways); /// Only use front face

	Reflection.Create(true, D3DState::eDepthMaskAll, D3DState::eLess,
		true, D3DState::eStencilDefaultReadMask, D3DState::eStencilDefaultWriteMask,
		D3DState::eStencilKeep, D3DState::eStencilKeep, D3DState::eStencilKeep, D3DState::eEqual,
		D3DState::eStencilKeep, D3DState::eStencilKeep, D3DState::eStencilKeep, D3DState::eEqual);   /// Only use front face
}

void AppDepthStencilTest::UpdateConstantBufferVS(const Matrix &world)
{
	Matrix wvp = Matrix::Transpose(world * Camera->GetViewMatrix() * Camera->GetProjMatrix());
	CBufferVS.Update(&wvp, sizeof(Matrix));
}

void AppDepthStencilTest::DrawFloorAndWalls(const Matrix &world)
{
	UpdateConstantBufferVS(world);

	Vec4 roomMaterial(0.0f, 0.0f, 0.0f, 1.0f);
	CBufferPS.Update(&roomMaterial, sizeof(Vec4));

	RoomMesh.Bind();
	D3DEngine::Instance().SetShaderResourceView(FloorTex, 0U, D3DShader::ePixelShader);
	D3DEngine::Instance().Draw(6U, 0U, eTriangleList);
	D3DEngine::Instance().SetShaderResourceView(WallTex, 0U, D3DShader::ePixelShader);
	D3DEngine::Instance().Draw(18U, 6U, eTriangleList);
}

void AppDepthStencilTest::DrawSphere(const Matrix &world)
{
	UpdateConstantBufferVS(world);

	SphereMesh.Bind();
	D3DEngine::Instance().SetShaderResourceView(SphereTex, 0U, D3DShader::ePixelShader);
	D3DEngine::Instance().DrawIndexed(SphereMesh.IndexCount, 0U, 0, eTriangleList);
}

void AppDepthStencilTest::DrawMirror(const Matrix &world)
{
	UpdateConstantBufferVS(world);

	Vec4 mirrorMaterial(0.0f, 0.0f, 0.0f, 0.5f);
	CBufferPS.Update(&mirrorMaterial, sizeof(Vec4));

	RoomMesh.Bind();
	D3DEngine::Instance().SetShaderResourceView(MirrorTex, 0U, D3DShader::ePixelShader);
	D3DEngine::Instance().Draw(6U, 24U, eTriangleList);
}

void AppDepthStencilTest::RenderScene()
{
	D3DEngine::Instance().ResetDefaultRenderSurfaces();
	D3DEngine::Instance().SetViewport(D3DViewport(0.0f, 0.0f, (float)Width, (float)Height));

	D3DEngine::Instance().SetVertexShader(VertexShader);
	D3DEngine::Instance().SetPixelShader(PixelShader);

	D3DEngine::Instance().SetConstantBuffer(CBufferVS, 0U, D3DShader::eVertexShader);
	D3DEngine::Instance().SetConstantBuffer(CBufferPS, 0U, D3DShader::ePixelShader);

	D3DEngine::Instance().SetSamplerState(D3DStaticState::LinearSampler, 0U, D3DShader::ePixelShader);

	/// Draw floor and walls
	Matrix worldFloorWall = Camera->GetWorldMatrix();
	DrawFloorAndWalls(worldFloorWall);

	/// Draw sphere
	Matrix translation = Matrix::Translation(SphereTrans.x, 2.0f + SphereTrans.y, -2.0f);
	Matrix worldSphere = Camera->GetWorldMatrix() * translation;
	DrawSphere(worldSphere);

	/// Draw mirror to stencil buffer, disable depth write, and set stencil value to 1
	/// Do not write mirror depth to depth buffer at this point, otherwise it will occlude the reflection.
	D3DEngine::Instance().SetBlendState(NoColorWrite);
	D3DEngine::Instance().SetDepthStencilState(MarkMirror, 0xffffffff);
	DrawMirror(worldFloorWall);
	D3DEngine::Instance().SetBlendState(D3DStaticState::NoneBlendState);

	/// Draw sphere reflection, remember reflect light also
	/// Enable depth write, only when stencil value equal to ref value can pass the test
	Matrix reflection = Matrix::Reflect(0.0f, 0.0f, 1.0f);
	worldSphere = worldSphere * reflection;
	D3DEngine::Instance().SetRasterizerState(D3DStaticState::SolidFrontCCW);
	D3DEngine::Instance().SetDepthStencilState(Reflection, 0xffffffff);
	DrawSphere(worldSphere);
	D3DEngine::Instance().SetDepthStencilState(D3DStaticState::NoneDepthStencilState, 0U);
	D3DEngine::Instance().SetRasterizerState(D3DStaticState::Solid);

	/// Draw the mirror to the back buffer as usual but with transparency blending so the reflection shows through.
	D3DEngine::Instance().SetBlendState(AlphaBlend);
	DrawMirror(worldFloorWall);
	D3DEngine::Instance().SetBlendState(D3DStaticState::NoneBlendState);
}

void AppDepthStencilTest::Update(float elapsedTime, float /*totalTime*/)
{
	if (GetAsyncKeyState('A') & 0x8000)
	{
		SphereTrans.x -= 1.0f * elapsedTime;
	}
	if (GetAsyncKeyState('D') & 0x8000)
	{
		SphereTrans.x += 1.0f * elapsedTime;
	}
	if (GetAsyncKeyState('W') & 0x8000)
	{
		SphereTrans.y += 1.0f * elapsedTime;
	}
	if (GetAsyncKeyState('S') & 0x8000)
	{
		SphereTrans.y -= 1.0f * elapsedTime;
	}
}