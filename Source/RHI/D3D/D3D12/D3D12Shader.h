#pragma once

#include "Rendering/RHI/RHIShader.h"
#include "RHI/D3D/D3D12/D3D12Types.h"

#include <array>
#include <string>
#include <vector>

class D3D12InputLayout : public RHIInputLayout
{
public:
	D3D12InputLayout(const RHIInputLayoutDesc& Desc);

	const std::vector<D3D12_INPUT_ELEMENT_DESC>& GetInputElements() const { return Elements; }
	uint32_t GetStride(uint32_t Slot) const;
	uint32_t GetMaxInputSlot() const { return MaxInputSlot; }
protected:
private:
	std::vector<D3D12_INPUT_ELEMENT_DESC> Elements;
	std::vector<std::string> SemanticNames;
	std::array<uint32_t, ERHILimitations::MaxVertexStreams> Strides{};
	uint32_t MaxInputSlot = 0u;
};

class D3D12Shader : public RHIShader
{
public:
	D3D12Shader(const RHIShaderDesc& Desc);

	const void* GetBytecode() const { return Bytecode.data(); }
	size_t GetBytecodeSize() const { return Bytecode.size(); }
protected:
private:
	std::vector<uint8_t> Bytecode;
};
