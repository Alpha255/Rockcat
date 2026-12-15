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

struct VSInput
{
    VK_LOCATION(0) float2 Position : POSITION;
};

struct VSOutput
{
    float4 Position : SV_POSITION;
    VK_LOCATION(0) float3 WorldPosition : POSITION;
};

VSOutput main(VSInput input)
{
    const float Extent = C.Model0.z;
    const float3 WorldPosition = float3(input.Position.x * Extent, 0.0f, input.Position.y * Extent);
    const float4 WorldPosition4 = float4(WorldPosition, 1.0f);

    VSOutput output;
    output.Position = float4(
        dot(WorldPosition4, C.Col0),
        -dot(WorldPosition4, C.Col1),
        dot(WorldPosition4, C.Col2),
        dot(WorldPosition4, C.Col3));
    output.WorldPosition = WorldPosition;
    return output;
}
