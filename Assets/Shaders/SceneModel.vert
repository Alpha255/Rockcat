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
    VK_LOCATION(0) float3 Position : POSITION;
    VK_LOCATION(1) float3 Normal : NORMAL;
    VK_LOCATION(2) float2 UV : TEXCOORD0;
    VK_LOCATION(3) float4 Color : COLOR0;
};

struct VSOutput
{
    float4 Position : SV_POSITION;
    VK_LOCATION(0) float3 WorldPosition : POSITION;
    VK_LOCATION(1) float3 WorldNormal : NORMAL;
    VK_LOCATION(2) float2 UV : TEXCOORD0;
    VK_LOCATION(3) float4 Color : COLOR0;
};

VSOutput main(VSInput input)
{
    const float4 LocalPosition = float4(input.Position, 1.0f);
    // C.Model3 carries the camera position for the fragment shader. Model transforms are affine,
    // so the W component is always 1.0.
    const float4 WorldPosition = float4(
        dot(LocalPosition, C.Model0),
        dot(LocalPosition, C.Model1),
        dot(LocalPosition, C.Model2),
        1.0f);

    const float3 WorldNormal = float3(
        dot(input.Normal, C.Model0.xyz),
        dot(input.Normal, C.Model1.xyz),
        dot(input.Normal, C.Model2.xyz));

    VSOutput output;
    output.Position = float4(
        dot(WorldPosition, C.Col0),
        -dot(WorldPosition, C.Col1),
        dot(WorldPosition, C.Col2),
        dot(WorldPosition, C.Col3));
    output.WorldPosition = WorldPosition.xyz;
    output.WorldNormal = WorldNormal;
    // AssimpSceneLoader uses aiProcess_FlipUVs, so the UVs already match the top-left origin of the
    // decoded texture images.
    output.UV = input.UV;
    output.Color = input.Color;
    return output;
}
