#pragma once

#include <imgui/imgui.h>

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

namespace BlenderIconDat
{
	struct Triangle
	{
		ImVec2 Points[3];
		ImU32 Color;
	};

	/// Blender stores its vector icons as triangle lists in small ".dat" files. The format is an
	/// 8-byte VCO header, then 6 bytes of XY coordinates and 12 bytes of RGBA per triangle.
	inline std::vector<Triangle> Load(const std::filesystem::path& Path)
	{
		std::ifstream Stream(Path, std::ios::binary);
		if (!Stream)
		{
			return {};
		}

		std::vector<uint8_t> Bytes((std::istreambuf_iterator<char>(Stream)), std::istreambuf_iterator<char>());
		if (Bytes.size() < 8u ||
			std::memcmp(Bytes.data(), "VCO\0", 4u) != 0 ||
			(Bytes.size() - 8u) % 18u != 0u)
		{
			return {};
		}

		const size_t TriangleCount = (Bytes.size() - 8u) / 18u;
		const size_t ColorOffset = 8u + TriangleCount * 6u;
		std::vector<Triangle> Triangles;
		Triangles.reserve(TriangleCount);
		for (size_t Index = 0u; Index < TriangleCount; ++Index)
		{
			const uint8_t* Coordinates = Bytes.data() + 8u + Index * 6u;
			const uint8_t* Color = Bytes.data() + ColorOffset + Index * 12u;
			Triangle Tri;
			for (int32_t Vertex = 0; Vertex < 3; ++Vertex)
			{
				Tri.Points[Vertex] = ImVec2(
					static_cast<float>(Coordinates[Vertex * 2]),
					255.0f - static_cast<float>(Coordinates[Vertex * 2 + 1]));
			}
			/// The .dat icons use one flat RGBA color per triangle.
			Tri.Color = IM_COL32(Color[0], Color[1], Color[2], Color[3]);
			Triangles.push_back(Tri);
		}
		return Triangles;
	}
}
