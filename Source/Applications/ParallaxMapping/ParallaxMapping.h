#pragma once

#include "RenderApp.h"
#include "D3DGeometry.h"
#include "D3DView.h"
#include "D3DLighting.h"

class AppParallaxMapping : public RenderApp
{
public:
	AppParallaxMapping() = default;
	~AppParallaxMapping() = default;

	virtual void Initialize() override;
	virtual void RenderScene() override;
protected:
	enum eMappingType
	{
		eNormalMapping,
		ePOMLearningOpenGL,
		eParallaxOcclusionMappingInACL,
		eParallaxMappingWithOffsetLimit,
		eParallaxOcclusionMapping,
		eDisplacementMapping,
		eMappingTypeCount
	};

private:
	Geometry::Mesh Floor;

	D3DVertexShader VertexShader;
	D3DVertexShader VSDisplacementMapping;
	D3DPixelShader PixelShader[eMappingTypeCount];

	D3DHullShader HullShader;
	D3DDomainShader DomainShader;

	D3DBuffer CBufferVS;
	D3DBuffer CBufferPS;

	Material FloorMaterial;

	D3DShaderResourceView HeightMap;

	bool Wireframe = false;

	int32_t MappingType = eNormalMapping;
};
