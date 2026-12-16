#pragma once

#include "Public/IRenderApplication.h"
#include "Public/Definitions.h"
#include "Public/Model.h"

class Box : public IRenderApplication
{
public:
	Box() = default;
	~Box() = default;

	void PrepareScene() override;
	void RenderScene() override;
protected:
	enum eSpecialEffect
	{
		eNone,
		eInversion,
		eGrayscale,
		eSharpen,
		eBlur,
		eEdgeDetection,
		eEffectCount
	};
private:
	Geometry::Model BoxModel;
	RBuffer CBufferVS;
	RVertexShader VS;
	RPixelShader PS[eEffectCount];
	RShaderResourceView DiffuseTex;

	int32_t Effect = eNone;
	bool bVSync = false;
	bool bWireframe = false;
};
