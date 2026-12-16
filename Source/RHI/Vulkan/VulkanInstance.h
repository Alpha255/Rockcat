#pragma once

#include "Rendering/RHI/RHIResource.h"
#include "RHI/Vulkan/VulkanLoader.h"

class VulkanInstance final
{
public:
	VulkanInstance(struct VulkanExtensionSettings& Settings, ERHIDebugLayerLevel DebugLayerLevel);

	~VulkanInstance();

	inline const vk::Instance& GetNative() const { assert(Instance); return Instance; }
private:
	void SetupRuntimeDebug(ERHIDebugLayerLevel DebugLayerLevel, bool EnableDebugUtils, bool EnableDebugReports);

	vk::Instance Instance;
	vk::DebugReportCallbackEXT DebugReportCallback;
	vk::DebugUtilsMessengerEXT DebugUtilsMessenger;
};
