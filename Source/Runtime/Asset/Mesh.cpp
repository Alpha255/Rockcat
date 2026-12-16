#include "Asset/Mesh.h"
#include "Rendering/RHI/RHIDevice.h"

MeshData::MeshData(
	uint32_t NumVertex, 
	uint32_t NumIndex, 
	uint32_t NumPrimitive, 
	bool HasNormal, 
	bool HasTangent,
	bool HasUV0, 
	bool HasUV1, 
	bool HasColor, 
	ERHIPrimitiveTopology PrimitiveTopology)
	: MeshProperty(
		NumVertex, 
		NumIndex, 
		NumPrimitive, 
		HasNormal, 
		HasTangent,
		HasUV0, 
		HasUV1, 
		HasColor,
		NumVertex >= std::numeric_limits<uint16_t>::max() ? ERHIIndexFormat::UInt32 : ERHIIndexFormat::UInt16,
		PrimitiveTopology)
{
	assert(NumVertex && NumIndex && NumPrimitive);

	VerticesData.Size += PositionStride * NumVertex; // Position
	VerticesData.Size += HasNormal ? PositionStride * NumVertex : 0u; // Normal
	VerticesData.Size += HasTangent ? PositionStride * NumVertex * 2u : 0u; // Tangent and BiTangent
	VerticesData.Size += HasUV0 ? PositionStride * NumVertex : 0u; // UV0
	VerticesData.Size += HasUV1 ? PositionStride * NumVertex : 0u; // UV1
	VerticesData.Size += HasColor ? ColorStride * NumVertex : 0u; // Color
	VerticesData.Data.reset(new std::byte[VerticesData.Size]());

	IndicesData.Size += NumIndex * static_cast<size_t>(GetIndexFormat());
	IndicesData.Data.reset(new std::byte[IndicesData.Size]());
}

RHIInputLayoutDesc MeshProperty::GetInputLayout(EVertexAttributes Attributes, ERHIVertexInputRate InputRate)
{
	RHIInputLayoutDesc Desc;
	uint32_t Binding = 0u;
	uint32_t Location = 0u;

	auto AddAttribute = [&Desc, &Binding, &Location, Attributes, InputRate](EVertexAttributes Attribute, size_t Stride, ERHIFormat Format, const char* Usage) {
		if ((Attributes & Attribute) == Attribute)
		{
			Desc.AddBinding(Binding++, Stride, InputRate)
				.AddAttribute(Location++, Stride, Format, Usage);
		}
	};

	AddAttribute(EVertexAttributes::Position, PositionStride, ERHIFormat::RGB32_Float, "POSITION");
	AddAttribute(EVertexAttributes::Normal, PositionStride, ERHIFormat::RGB32_Float, "NORMAL");
	AddAttribute(EVertexAttributes::Tangent, PositionStride, ERHIFormat::RGB32_Float, "TANGENT");
	AddAttribute(EVertexAttributes::Tangent, PositionStride, ERHIFormat::RGB32_Float, "BITANGENT");
	AddAttribute(EVertexAttributes::UV0, PositionStride, ERHIFormat::RGB32_Float, "TEXCOORD0");
	AddAttribute(EVertexAttributes::UV1, PositionStride, ERHIFormat::RGB32_Float, "TEXCOORD1");
	AddAttribute(EVertexAttributes::Color, ColorStride, ERHIFormat::RGBA32_Float, "COLOR");

	return Desc;
}

StaticMesh::StaticMesh(const MeshProperty& Properties)
	: MeshProperty(Properties)
{
}

StaticMesh::StaticMesh(const MeshData& Data)
	: MeshProperty(Data)
	, MeshDataPtr(std::make_shared<MeshData>(Data))
{
}

const RHIBuffer* PrimitiveBuffers::GetVertexBuffer(EVertexAttributes Attributes) const
{
	switch (Attributes)
	{
	case EVertexAttributes::Position:
		return VertexBuffers[0u].get();
	case EVertexAttributes::Normal:
		return VertexBuffers[1u].get();
	case EVertexAttributes::Tangent:
		return VertexBuffers[2u].get();
	case EVertexAttributes::UV0:
		return VertexBuffers[3u].get();
	case EVertexAttributes::UV1:
		return VertexBuffers[4u].get();
	case EVertexAttributes::Color:
		return VertexBuffers[5u].get();
	}
	return nullptr;
}

void PrimitiveBuffers::CreateRHI(const MeshData& Data, RHIDevice& Device)
{
	RHIBufferDesc Desc;
	if (Data.GetNumIndex())
	{
		assert(Data.IndicesData.Data);

		Desc.SetUsages(ERHIBufferUsageFlags::IndexBuffer)
			.SetAccessFlags(ERHIDeviceAccessFlags::GpuRead)
			.SetPermanentStates(ERHIResourceState::IndexBuffer)
			.SetSize(Data.GetIndexDataSize())
			.SetInitialData(Data.IndicesData.Data.get());
			//.SetName(String::Format("%s-IndexBuffer", Data.GetName()));
		IndexBuffer = Device.CreateBuffer(Desc);
	}

	if (Data.GetNumVertex())
	{
		assert(Data.VerticesData.Data);

		Desc.SetUsages(ERHIBufferUsageFlags::VertexBuffer)
			.SetPermanentStates(ERHIResourceState::VertexBuffer)
			.SetSize(Data.GetPositionDataSize())
			.SetInitialData(Data.VerticesData.Data.get() + Data.GetPositionOffset());
			//.SetName(String::Format("%s-VertexPosition", Data.GetName()));
		VertexBuffers[0u] = Device.CreateBuffer(Desc);

		auto CreateVerteBuffer = [&Data, &Device, &Desc, this](bool ShouldCreate, size_t Size, size_t Offset, size_t Index) {
			if (ShouldCreate)
			{
				Desc.SetSize(Size)
					.SetInitialData(Data.VerticesData.Data.get() + Offset);
					//.SetName(std::move(Name));
				VertexBuffers[Index] = Device.CreateBuffer(Desc);
			}
		};

		CreateVerteBuffer(Data.HasNormal(), Data.GetNormalDataSize(), Data.GetNormalOffset(), 1u);
			//String::Format("%s-VertexNormal", Data.GetName()));

		CreateVerteBuffer(Data.HasTangent(), Data.GetTangentDataSize(), Data.GetTangentOffset(), 2u);
			//String::Format("%s-VertexTangent", Data.GetName()));

		CreateVerteBuffer(Data.HasUV0(), Data.GetUV0DataSize(), Data.GetUV0Offset(), 3u);
			//String::Format("%s-VertexUV0", Data.GetName()));

		CreateVerteBuffer(Data.HasUV1(), Data.GetUV1DataSize(), Data.GetUV1Offset(), 4u);
			//String::Format("%s-VertexUV1", Data.GetName()));

		CreateVerteBuffer(Data.HasColor(), Data.GetColorDataSize(), Data.GetColorOffset(), 5u);
			//String::Format("%s-VertexColor", Data.GetName()));
	}
}
