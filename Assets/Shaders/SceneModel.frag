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
    VK_LOCATION(1) float3 WorldNormal : NORMAL;
    VK_LOCATION(2) float2 UV : TEXCOORD0;
    VK_LOCATION(3) float4 Color : COLOR0;
};

VK_BINDING(0, 0) Texture2D Albedo : register(t0);
VK_BINDING(1, 0) SamplerState AlbedoSampler : register(s0);

float4 main(PSInput input) : SV_TARGET
{
    const float4 TextureColor = Albedo.Sample(AlbedoSampler, input.UV);
    const float4 BaseColor = TextureColor * input.Color;
    clip(BaseColor.a - 0.08f);

    const float3 Normal = normalize(input.WorldNormal);
    const float3 LightDirection1 = normalize(float3(0.35f, 0.8f, 0.45f));
    const float3 LightDirection2 = normalize(float3(-0.55f, 0.35f, -0.5f));

    const float Diffuse = 0.22f +
        0.72f * saturate(dot(Normal, LightDirection1)) +
        0.18f * saturate(dot(Normal, LightDirection2));

    return float4(BaseColor.rgb * Diffuse, 1.0f);
}
