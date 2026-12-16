#pragma once

#include "Core/Name.h"
#include "Rendering/RHI/RHIFormat.h"
//#include <d3d11.h>

enum ERHILimitations : uint8_t
{
	MaxRenderTargets = 8, // D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT
	MaxViewports = 16, // D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE
	MaxScissorRects = 16, // D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE
	MaxSamplers = 16, // D3D11_COMMONSHADER_SAMPLER_SLOT_COUNT
	MaxUniformBuffers = 14, // D3D11_COMMONSHADER_CONSTANT_BUFFER_API_SLOT_COUNT
	MaxImages = 128, // D3D11_COMMONSHADER_INPUT_RESOURCE_REGISTER_COUNT
	MaxRWBufferss = 64, // D3D11_1_UAV_SLOT_COUNT
	MaxVertexStreams = 32 // D3D11_IA_VERTEX_INPUT_RESOURCE_SLOT_COUNT
};

enum class ERHIIndexFormat : uint8_t
{
	UInt16 = sizeof(uint16_t),
	UInt32 = sizeof(uint32_t)
};

enum class ERHIResourceType : uint8_t
{
	Unknown,
	Sampler,
	CombinedImageSampler,
	SampledImage,
	StorageImage,
	UniformTexelBuffer,
	StorageTexelBuffer,
	UniformBuffer,
	StorageBuffer,
	UniformBufferDynamic,
	StorageBufferDynamic,
	InputAttachment,
	PushConstants
};

enum class ERHIDeviceAccessFlags : uint8_t
{
	None,
	GpuRead = 1 << 0,
	GpuReadWrite = 1 << 1,
	CpuRead = 1 << 2,
	CpuWrite = 1 << 3,
	GpuReadCpuWrite = 1 << 4
};
ENUM_FLAG_OPERATORS(ERHIDeviceAccessFlags)

enum class ERHIBufferUsageFlags : uint16_t
{
	None,
	VertexBuffer = 1 << 0,
	IndexBuffer = 1 << 1,
	UniformBuffer = 1 << 2,
	ShaderResource = 1 << 3,
	StreamOutput = 1 << 4,
	RenderTarget = 1 << 5,
	DepthStencil = 1 << 6,
	UnorderedAccess = 1 << 7,
	IndirectBuffer = 1 << 8,
	InputAttachment = 1 << 9,
	ByteAddressBuffer = 1 << 10,
	StructuredBuffer = 1 << 12,
	AccelerationStructure = 1 << 13
};
ENUM_FLAG_OPERATORS(ERHIBufferUsageFlags)

enum class ERHIResourceState : uint32_t
{
	Unknown = 0xFFFFFFFF,
	Common = 0x0,
	VertexBuffer = 0x1,
	UniformBuffer = 0x2,
	IndexBuffer = 0x4,
	RenderTarget = 0x8,
	UnorderedAccess = 0x10,
	DepthWrite = 0x20,
	DepthRead = 0x40,
	StreamOut = 0x80,
	IndirectArgument = 0x100,
	TransferDst = 0x200,
	TransferSrc = 0x400,
	ResolveDst = 0x800,
	ResolveSrc = 0x1000,
	AccelerationStructure = 0x2000,
	ShadingRate = 0x4000,
	ShaderResource = 0x8000,
	Present = 0x10000,
	InputAttachment = 0x20000
};
ENUM_FLAG_OPERATORS(ERHIResourceState)

enum class ERHIDebugLayerLevel
{
	None,
	Info,
	Warning,
	Error,
	Verbose
};

enum class ERHISampleCount : uint8_t
{
	Sample_1_Bit = 1 << 0,
	Sample_2_Bit = 1 << 1,
	Sample_4_Bit = 1 << 2,
	Sample_8_Bit = 1 << 3,
	Sample_16_Bit = 1 << 4,
	Sample_32_Bit = 1 << 5,
	Sample_64_Bit = 1 << 6
};

enum class ERHICompareFunc : uint8_t
{
	Always,
	Never,
	Less,
	LessOrEqual,
	Equal,
	NotEqual,
	Greater,
	GreaterOrEqual
};

template<class T>
class RHIObject
{
public:
	using Type = std::remove_extent_t<T>;

	RHIObject() = default;

	explicit RHIObject(Type* Handle)
		: Handle(Handle)
	{
	}

	RHIObject(const RHIObject& Other)
		: Handle(Other.Handle)
	{
	}

	RHIObject(RHIObject&& Other)
		: Handle(Other.Handle)
	{
		std::exchange(Other.Handle, {});
	}

	RHIObject& operator=(const RHIObject& Other)
	{
		if (Handle != Other.Handle)
		{
			Handle = Other.Handle;
		}
		return *this;
	}

	RHIObject& operator=(RHIObject&& Other)
	{
		if (Handle != Other.Handle)
		{
			Handle = std::exchange(Other.Handle, {});
		}
		return *this;
	}

	bool operator()() const { return IsValid(); }

	virtual ~RHIObject() { std::exchange(Handle, {}); }

	inline T** Reference() { return &Handle; }
	inline const T** Reference() const { return &Handle; }

	inline T* Get() { assert(Handle); return Handle; }
	inline const T* const Get() const { assert(Handle); return Handle;}

	inline T* operator->() { assert(Handle); return Handle; }
	inline T* operator->() const { assert(Handle); return Handle; }

	inline const bool IsValid() const { return Handle != nullptr; }

	inline intptr_t ToIntPtr() const { return reinterpret_cast<intptr_t>(Handle); }
protected:
	T* Handle = nullptr;
};

class RHIResource
{
public:
	RHIResource() = default;
	virtual ~RHIResource() = default;

	RHIResource(const Name& DebugName)
		: DebugName(DebugName)
	{
	}

	RHIResource(Name&& DebugName)
		: DebugName(std::move(DebugName))
	{
	}

	virtual void SetDebugName(Name&& InName) { this->DebugName = std::move(InName); }
	inline const Name& GetDebugName() const { return DebugName; }
private:
	Name DebugName;
};

class RHIRenderResource
{
public:
	RHIRenderResource() = default;
	virtual ~RHIRenderResource() = default;

protected:
	virtual void InitRHI(class RHICommandlist& Commandlist) = 0;
	virtual void ReleaseRHI() = 0;
};