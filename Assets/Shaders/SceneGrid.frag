#include "Shaders/Definitions.hlsli"

struct PushConstants
{
    float4 Col0;
    float4 Col1;
    float4 Col2;
    float4 Col3;
    float4 Model0;
    float4 Model1;
    float4 Model2;
    float4 Model3;
};

VK_PUSH_CONSTANT PushConstants C;

struct PSInput
{
    VK_LOCATION(0) float3 WorldPosition : POSITION;
};

float4 main(PSInput input) : SV_TARGET
{
    const float Spacing = max(C.Model0.x, 0.0001f);
    const float FadeDistance = max(C.Model0.y, 0.0001f);

    const float2 GridCoord = input.WorldPosition.xz / Spacing;
    const float2 GridWidth = max(fwidth(GridCoord), float2(0.0001f, 0.0001f));
    const float2 GridCell = abs(frac(GridCoord - 0.5f) - 0.5f) / GridWidth;
    const float Minor = 1.0f - saturate(min(GridCell.x, GridCell.y));

    const float2 MajorCoord = GridCoord / 10.0f;
    const float2 MajorWidth = max(fwidth(MajorCoord), float2(0.0001f, 0.0001f));
    const float2 MajorCell = abs(frac(MajorCoord - 0.5f) - 0.5f) / MajorWidth;
    const float Major = 1.0f - saturate(min(MajorCell.x, MajorCell.y));

    const float2 AxisWidth = max(fwidth(input.WorldPosition.xz), float2(0.0001f, 0.0001f));
    const float AxisZ = 1.0f - saturate(abs(input.WorldPosition.x) / AxisWidth.x);
    const float AxisX = 1.0f - saturate(abs(input.WorldPosition.z) / AxisWidth.y);

    float3 Color = float3(0.329f, 0.329f, 0.329f);
    float Alpha = Minor * 0.40f;

    Color = lerp(Color, float3(0.329f, 0.329f, 0.329f), Major);
    Alpha = max(Alpha, Major * 0.70f);

    Color = lerp(Color, float3(1.0f, 0.2f, 0.322f), AxisX);
    Alpha = max(Alpha, AxisX);

    Color = lerp(Color, float3(0.545f, 0.863f, 0.0f), AxisZ);
    Alpha = max(Alpha, AxisZ);

    const float Distance = length(input.WorldPosition - C.Model1.xyz);
    const float Fade = saturate(1.0f - Distance / FadeDistance);
    return float4(Color, Alpha * Fade);
}
