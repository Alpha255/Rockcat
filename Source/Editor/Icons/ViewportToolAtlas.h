#pragma once

#include <cstdint>

namespace ViewportToolIcons
{
	/// The four Blender toolbar icons are pre-rasterized from their source .dat triangle geometry
	/// with supersampling. Feeding those tiny triangles straight to ImDrawList at toolbar size leaves
	/// their edges on the rasterizer grid and produces visible stair-stepping.

	/// Unique ImGui texture ID shared by the editor and the renderer that registers the atlas.
	inline constexpr uint64_t AtlasTextureId = 0x56494557544F4F4Cull;
	inline constexpr int32_t AtlasColumns = 4;
	inline constexpr int32_t IconCount = 4;
	inline constexpr const char* AtlasRelativePath = "Icons/ViewportTools/ViewportToolIcons.png";

	inline constexpr float GetU0(int32_t Index)
	{
		return static_cast<float>(Index) / static_cast<float>(AtlasColumns);
	}

	inline constexpr float GetU1(int32_t Index)
	{
		return static_cast<float>(Index + 1) / static_cast<float>(AtlasColumns);
	}
}
