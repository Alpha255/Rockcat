#pragma once

#include "Core/Math/Color.h"
#include "Core/Cereal.h"
#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

static inline ImVec2 operator+(const ImVec2& Left, const float Value)
{
    return ImVec2(Left.x + Value, Left.y + Value);
}
static inline ImVec2 operator-(const ImVec2& Left, const float Value)
{
    return ImVec2(Left.x - Value, Left.y - Value);
}
static inline ImVec2 operator*(const ImVec2& Left, const float Right)
{
    return ImVec2(Left.x * Right, Left.y * Right);
}
static inline ImVec2 operator/(const ImVec2& Left, const float Right)
{
    return ImVec2(Left.x / Right, Left.y / Right);
}
static inline ImVec2 operator+(const ImVec2& Left, const ImVec2& Right)
{
    return ImVec2(Left.x + Right.x, Left.y + Right.y);
}
static inline ImVec2 operator-(const ImVec2& Left, const ImVec2& Right)
{
    return ImVec2(Left.x - Right.x, Left.y - Right.y);
}
static inline ImVec2 operator*(const ImVec2& Left, const ImVec2& Right)
{
    return ImVec2(Left.x * Right.x, Left.y * Right.y);
}
static inline ImVec2 operator/(const ImVec2& Left, const ImVec2& Right)
{
    return ImVec2(Left.x / Right.x, Left.y / Right.y);
}

static inline ImVec4 operator+(const ImVec4& Left, const float Value)
{
    return ImVec4(Left.x + Value, Left.y + Value, Left.z + Value, Left.w + Value);
}
static inline ImVec4 operator-(const ImVec4& Left, const float Value)
{
    return ImVec4(Left.x - Value, Left.y - Value, Left.z - Value, Left.w - Value);
}
static inline ImVec4 operator*(const ImVec4& Left, const float Right)
{
    return ImVec4(Left.x * Right, Left.y * Right, Left.z * Right, Left.w * Right);
}
static inline ImVec4 operator/(const ImVec4& Left, const float Right)
{
    return ImVec4(Left.x / Right, Left.y / Right, Left.z / Right, Left.w / Right);
}
static inline ImVec4 operator+(const ImVec4& Left, const ImVec4& Right)
{
    return ImVec4(Left.x + Right.x, Left.y + Right.y, Left.z + Right.z, Left.w + Right.w);
}
static inline ImVec4 operator-(const ImVec4& Left, const ImVec4& Right)
{
    return ImVec4(Left.x - Right.x, Left.y - Right.y, Left.z - Right.z, Left.w - Right.w);
}
static inline ImVec4 operator*(const ImVec4& Left, const ImVec4& Right)
{
    return ImVec4(Left.x * Right.x, Left.y * Right.y, Left.z * Right.z, Left.w * Right.w);
}
static inline ImVec4 operator/(const ImVec4& Left, const ImVec4& Right)
{
    return ImVec4(Left.x / Right.x, Left.y / Right.y, Left.z / Right.z, Left.w / Right.w);
}

template<class Archive>
void serialize(Archive& Ar, ImVec2& Vec2)
{
    Ar(
        CEREAL_NVP(Vec2.x),
        CEREAL_NVP(Vec2.y)
    );
}

template<class Archive>
void serialize(Archive& Ar, ImVec4& Vec4)
{
    Ar(
        CEREAL_NVP(Vec4.x),
        CEREAL_NVP(Vec4.y),
        CEREAL_NVP(Vec4.z),
        CEREAL_NVP(Vec4.w)
    );
}

namespace ImGui
{
    void DrawItemActivityOutline(float Rounding, bool DrawWhenInactive);

    void DrawToolTip(const char* Tip);

    bool SearchInputWithIcon(const char* Id, const char* Hint, const char* Icon, char* Buffer, int BufferSize, float Width);

    bool BlenderCheckbox(const char* Label, bool& Value);

    /// Draws a checkbox with the same procedural rounded rectangle and six-vertex check mark
    /// as Blender's checkbox widget.
    bool BlenderCheckBox2(const char* Label, bool& Value);

    /// Texture and source UVs for the three SVG checkbox masks. The UVs must bound the icon
    /// artwork itself (without the atlas cell padding), and the texture must use a white alpha
    /// mask so the widget can tint it with the themed checkbox colors.
    struct BlenderCheckBoxIcons
    {
        ImTextureRef Texture;
        ImVec2 CheckedUvMin = ImVec2(0.0f, 0.0f);
        ImVec2 CheckedUvMax = ImVec2(0.0f, 0.0f);
        ImVec2 UncheckedUvMin = ImVec2(0.0f, 0.0f);
        ImVec2 UncheckedUvMax = ImVec2(0.0f, 0.0f);
        ImVec2 CheckmarkUvMin = ImVec2(0.0f, 0.0f);
        ImVec2 CheckmarkUvMax = ImVec2(0.0f, 0.0f);
    };

    /// Optional mask-based variant using the generated BlenderCheckBox2 SVGs.
    bool BlenderCheckBox2Svg(const char* Label, bool& Value, const BlenderCheckBoxIcons& Icons);

    bool BeginMenuWithStress(const char* Label, bool Enabled = true);

    bool MenuItemWithStress(const char* Label, const char* Shortcut = nullptr, bool Selected = false, bool Enabled = true);
}
