#include "RHI/D3D/D3D12/D3D12Shader.h"
#include "Rendering/Shader/Shader.h"

#include <cctype>
#include <cstring>

namespace
{
	/// D3D12 splits a semantic into a name and a numeric index, while RHIVertexAttribute stores the
	/// usual combined spelling ("TEXCOORD0", "POSITION").
	void SplitSemantic(const std::string& Usage, std::string& OutName, uint32_t& OutIndex)
	{
		size_t DigitStart = Usage.size();
		while (DigitStart > 0u && std::isdigit(static_cast<unsigned char>(Usage[DigitStart - 1u])))
		{
			--DigitStart;
		}

		OutName = Usage.substr(0u, DigitStart);
		if (OutName.empty())
		{
			OutName = "ATTRIBUTE";
		}

		OutIndex = 0u;
		if (DigitStart < Usage.size())
		{
			OutIndex = static_cast<uint32_t>(std::stoul(Usage.substr(DigitStart)));
		}
	}
}

D3D12InputLayout::D3D12InputLayout(const RHIInputLayoutDesc& Desc)
{
	size_t AttributeCount = 0u;
	for (const RHIInputLayoutDesc::RHIVertexInputBinding& Binding : Desc.Bindings)
	{
		AttributeCount += Binding.Attributes.size();
	}
	SemanticNames.reserve(AttributeCount);
	Elements.reserve(AttributeCount);

	for (const RHIInputLayoutDesc::RHIVertexInputBinding& Binding : Desc.Bindings)
	{
		assert(Binding.Binding < ERHILimitations::MaxVertexStreams);
		Strides[Binding.Binding] = Binding.Stride;
		MaxInputSlot = std::max(MaxInputSlot, Binding.Binding + 1u);

		uint32_t Offset = 0u;
		for (const RHIInputLayoutDesc::RHIVertexAttribute& Attribute : Binding.Attributes)
		{
			std::string SemanticName;
			uint32_t SemanticIndex = 0u;
			SplitSemantic(Attribute.Usage, SemanticName, SemanticIndex);

			D3D12_INPUT_ELEMENT_DESC Element{};
			Element.SemanticName = SemanticNames.emplace_back(std::move(SemanticName)).c_str();
			Element.SemanticIndex = SemanticIndex;
			Element.Format = ::GetFormat(Attribute.Format);
			Element.InputSlot = Binding.Binding;
			Element.AlignedByteOffset = Offset;
			Element.InputSlotClass = Binding.InputRate == ERHIVertexInputRate::Instance
				? D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA
				: D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA;
			Element.InstanceDataStepRate = Binding.InputRate == ERHIVertexInputRate::Instance ? 1u : 0u;
			Elements.push_back(Element);

			Offset += Attribute.Stride;
		}
	}
}

uint32_t D3D12InputLayout::GetStride(const uint32_t Slot) const
{
	return Slot < Strides.size() ? Strides[Slot] : 0u;
}

D3D12Shader::D3D12Shader(const RHIShaderDesc& Desc)
	: RHIShader(Desc)
{
	if (Desc.Binary)
	{
		const DataBlock& Blob = Desc.Binary->GetBlob();
		if (Blob.IsValid())
		{
			const std::byte* Data = Blob.GetRawData() + Blob.GetOffset();
			Bytecode.resize(Blob.GetSize());
			std::memcpy(Bytecode.data(), Data, Blob.GetSize());
		}
	}
}
