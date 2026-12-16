#pragma once

#include "Core/String.h"
#include "Rendering/RHI/RHIResource.h"
#include "Core/SpdLogging.h"
#include <d3d11.h>
#include <d3d11_1.h>
#include <d3d11_2.h>
#include <d3d11_3.h>
#include <d3d11_4.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>

template<class HwObjectType>
class D3DHwResource : public RHIResource
{
public:
	using NativeType = std::remove_extent_t<HwObjectType>;

	D3DHwResource() = default;

	D3DHwResource(HwObjectType* Handle)
		: Native(Handle)
	{
		assert(Handle);
		Handle->AddRef();
	}

	D3DHwResource(const D3DHwResource& Other)
	{
		if (Native != Other.Native)
		{
			if (Native)
			{
				Native->Release();
			}

			if (Other.Native)
			{
				Other.Native->AddRef();
			}

			Native = Other.Native;
		}
	}

	D3DHwResource(D3DHwResource&& Other)
	{
		if (Native != Other.Native)
		{
			if (Native)
			{
				Native->Release();
			}

			Native = std::exchange(Other.Native, nullptr);
		}
	}

	D3DHwResource& operator=(const D3DHwResource& Other)
	{
		if (Native != Other.Native)
		{
			if (Native)
			{
				Native->Release();
			}

			if (Other.Native)
			{
				Other.Native->AddRef();
			}

			Native = Other.Native;
		}

		return *this;
	}

	void SetDebugName(Name&& InDebugName) override final
	{
		assert(Native);
#if 0
		Native->SetPrivateData(WKPDID_D3DDebugObjectName, static_cast<uint32_t>(std::strlen(InDebugName)), InDebugName);
		auto LDebugName = String::ToWide(InDebugName);
		Native->SetName(LDebugName.c_str());
#endif
		RHIResource::SetDebugName(std::move(InDebugName));
	}

	FORCEINLINE HwObjectType** Reference() { return &Native; }
	FORCEINLINE const HwObjectType** Reference() const { return &Native; }

	FORCEINLINE HwObjectType* operator->() { assert(Native); return Native; }
	FORCEINLINE HwObjectType* operator->() const { assert(Native); return Native; }

	FORCEINLINE HwObjectType* GetNative() { assert(Native); return Native; }
	FORCEINLINE HwObjectType* GetNative() const { assert(Native); return Native; }

	FORCEINLINE bool IsValid() const { return Native != nullptr; }

	virtual ~D3DHwResource()
	{
		if (Native)
		{
			Native->Release();
			Native = nullptr;
		}
	}
protected:
	HwObjectType* Native = nullptr;
private:
};

namespace D3DResult
{
	const char* const ToString(::HRESULT Result);
};

#define VERIFY_D3D11(Func)                                                                 \
{                                                                                          \
	::HRESULT Result = (Func);                                                             \
	if (FAILED(Result))                                                                    \
	{                                                                                      \
		LOG_ERROR(LogD3D11, "Failed to invoke D3D11API, {}", D3DResult::ToString(Result)); \
		assert(0);                                                                         \
	}                                                                                      \
}

#define VERIFY_D3D12(Func)                                                                 \
{                                                                                          \
	::HRESULT Result = (Func);                                                             \
	if (FAILED(Result))                                                                    \
	{                                                                                      \
		LOG_ERROR(LogD3D12, "Failed to invoke D3D12API, {}", D3DResult::ToString(Result)); \
		assert(0);                                                                         \
	}                                                                                      \
}

#define DECLARE_D3D_HWOBJECT(ClassName, HWInterface) \
class ClassName : public D3DHwResource<HWInterface>  \
{                                                    \
public:                                              \
	using D3DHwResource::D3DHwResource;              \
};

DECLARE_D3D_HWOBJECT(DxgiFactory0, IDXGIFactory)
DECLARE_D3D_HWOBJECT(DxgiFactory1, IDXGIFactory1)
DECLARE_D3D_HWOBJECT(DxgiFactory2, IDXGIFactory2)
DECLARE_D3D_HWOBJECT(DxgiFactory3, IDXGIFactory3)
DECLARE_D3D_HWOBJECT(DxgiFactory4, IDXGIFactory4)
DECLARE_D3D_HWOBJECT(DxgiFactory5, IDXGIFactory5)
DECLARE_D3D_HWOBJECT(DxgiFactory6, IDXGIFactory6)
DECLARE_D3D_HWOBJECT(DxgiFactory7, IDXGIFactory7)

DECLARE_D3D_HWOBJECT(DxgiAdapter0, IDXGIAdapter)
DECLARE_D3D_HWOBJECT(DxgiAdapter1, IDXGIAdapter1)
DECLARE_D3D_HWOBJECT(DxgiAdapter2, IDXGIAdapter2)
DECLARE_D3D_HWOBJECT(DxgiAdapter3, IDXGIAdapter3)
DECLARE_D3D_HWOBJECT(DxgiAdapter4, IDXGIAdapter4)

DECLARE_D3D_HWOBJECT(DxgiSwapChain0, IDXGISwapChain)
DECLARE_D3D_HWOBJECT(DxgiSwapChain1, IDXGISwapChain1)
DECLARE_D3D_HWOBJECT(DxgiSwapChain2, IDXGISwapChain2)
DECLARE_D3D_HWOBJECT(DxgiSwapChain3, IDXGISwapChain3)
DECLARE_D3D_HWOBJECT(DxgiSwapChain4, IDXGISwapChain4)

DECLARE_D3D_HWOBJECT(DxgiOutput0, IDXGIOutput)
DECLARE_D3D_HWOBJECT(DxgiOutput1, IDXGIOutput1)
DECLARE_D3D_HWOBJECT(DxgiOutput2, IDXGIOutput2)
DECLARE_D3D_HWOBJECT(DxgiOutput3, IDXGIOutput3)
DECLARE_D3D_HWOBJECT(DxgiOutput4, IDXGIOutput4)
DECLARE_D3D_HWOBJECT(DxgiOutput5, IDXGIOutput5)
DECLARE_D3D_HWOBJECT(DxgiOutput6, IDXGIOutput6)

DECLARE_D3D_HWOBJECT(D3DBlob, ID3DBlob)

/// https://docs.microsoft.com/en-us/windows/win32/api/dxgi1_3/nf-dxgi1_3-createdxgifactory2
class DxgiFactory : public DxgiFactory0
{
public:
	DxgiFactory(bool EnableDebug);
};

class DxgiAdapter : public DxgiAdapter0
{
public:
	using DxgiAdapter0::DxgiAdapter0;
	DxgiAdapter(const DxgiFactory& Factory);
};

inline uint32_t CalcSubresource(uint32_t MipLevel, uint32_t ArrayLayer, uint32_t NumMips, uint32_t NumArray, uint32_t PlaneSlice)
{
	return MipLevel + (ArrayLayer * NumMips) + (PlaneSlice * NumMips * NumArray);
}

DECLARE_LOGGER_CATEGORY(LogD3D11);
DECLARE_LOGGER_CATEGORY(LogD3D12);
