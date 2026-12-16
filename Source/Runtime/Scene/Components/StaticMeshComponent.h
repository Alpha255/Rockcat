#pragma once

#include "Scene/Components/PrimitiveComponent.h"

class StaticMeshComponent : public PrimitiveComponent
{
public:
	REGISTER_COMPONENT(StaticMeshComponent, PrimitiveComponent);

	using PrimitiveComponent::PrimitiveComponent;

	inline bool HasMesh() const { return MeshPtr != nullptr; }

	inline void SetMesh(std::shared_ptr<class StaticMesh>& Mesh) { MeshPtr = Mesh; }
	inline const class StaticMesh& GetMesh() const
	{
		assert(MeshPtr);
		return *MeshPtr;
	}

	inline void SetMaterialProperty(std::shared_ptr<struct MaterialProperty>& InMaterial){ this->Material = InMaterial; }
	inline const struct MaterialProperty& GetMaterialProperty() const
	{
		assert(Material);
		return *Material;
	}

	inline struct MaterialProperty& GetMaterialProperty()
	{
		assert(Material);
		return *Material;
	}

	inline bool HasMaterialProperty() const { return Material != nullptr; }
protected:
private:
	std::shared_ptr<class StaticMesh> MeshPtr;
	std::shared_ptr<struct MaterialProperty> Material;
};
