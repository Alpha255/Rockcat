#pragma once

#include "RHI/Vulkan/VulkanTypes.h"
#include "RHI/Vulkan/VulkanDevelopSettings.h"

#define VK_LAYER_KHRONOS_VALIDATION_NAME "VK_LAYER_KHRONOS_validation"

using VulkanLayerArray = std::vector<std::unique_ptr<class VulkanLayer>>;
using VulkanExtensionArray = std::vector<std::unique_ptr<class VulkanExtension>>;

template<class LastStruct, class NextStruct>
inline void SetPNext(LastStruct& Last, NextStruct& Next)
{
	Next.pNext = (void*)Last.pNext;
	Last.pNext = (void*)&Next;
}

class VulkanLayer
{
public:
	using OnInstanceCreation = std::function<void(const VulkanExtensionSettings&, vk::InstanceCreateInfo&)>;
	using OnDeviceCreation = std::function<void(const VulkanExtensionSettings&, vk::DeviceCreateInfo&)>;

	VulkanLayer(const char* Name, bool Supported, bool Needed, bool* EnabledInConfig)
		: LayerName(Name)
		, Supported(Supported)
		, Needed(Needed)
		, EnabledInConfig(EnabledInConfig)
	{
	}

	inline bool IsEnabled() const { return EnabledInConfig ? (*EnabledInConfig && Supported) : Supported; }
	inline bool IsSupported() const { return Supported; }
	inline bool IsNeeded() const { return Needed; }
	inline uint32_t GetSpecVersion() const { return SpecVersion; }
	inline const char* GetName() const { return LayerName.data(); }
	inline OnInstanceCreation& GetOnInstanceCreation() { return InstanceCreationCallback; }
	inline OnDeviceCreation& GetOnDeviceCreation() { return DeviceCreationCallback; }

	inline void SetOnInstanceCreation(OnInstanceCreation&& Func) { InstanceCreationCallback = std::move(Func); }
	inline void SetOnDeviceCreation(OnDeviceCreation&& Func) { DeviceCreationCallback = std::move(Func); }

	static VulkanLayerArray GetWantedInstanceLayers(VulkanExtensionSettings& Configs);
	static VulkanLayerArray GetWantedDeviceLayers(VulkanExtensionSettings& Configs);
protected:
	friend class VulkanInstance;
	friend class VulkanDevice;

	void SetEnabledInConfig(bool Enabled) { if (EnabledInConfig) { *EnabledInConfig = Enabled; } }
	void SetSpecVersion(uint32_t Version) { SpecVersion = Version; }
private:
	std::string_view LayerName;
	bool Supported = false;
	bool Needed = false;
	uint32_t SpecVersion = 0u;
	bool* EnabledInConfig = nullptr;
	OnInstanceCreation InstanceCreationCallback;
	OnDeviceCreation DeviceCreationCallback;
};

class VulkanExtension : public VulkanLayer
{
public:
	using VulkanLayer::VulkanLayer;

	static VulkanExtensionArray GetWantedInstanceExtensions(VulkanExtensionSettings& Configs);
	static VulkanExtensionArray GetWantedDeviceExtensions(VulkanExtensionSettings& Configs);
};

void LogEnabledLayerAndExtensions(const VulkanLayerArray& Layers, const VulkanExtensionArray& Extensions, const char* Category);
