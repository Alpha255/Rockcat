#include "Shaders/Definitions.hlsli"
#include "Shaders/SceneEnvironment.hlsli"

struct PSInput
{
    VK_LOCATION(0) float3 Direction : TEXCOORD0;
};

float3 ACESFilm(float3 Color)
{
    const float A = 2.51f;
    const float B = 0.03f;
    const float C = 2.43f;
    const float D = 0.59f;
    const float E = 0.14f;
    return saturate((Color * (A * Color + B)) / (Color * (C * Color + D) + E));
}

float3 LinearToSrgb(float3 LinearColor)
{
    return min(LinearColor * 12.92f, pow(max(LinearColor, 0.00313067f), 1.0f / 2.4f) * 1.055f - 0.055f);
}

float4 main(PSInput Input) : SV_TARGET
{
    const float3 Direction = normalize(Input.Direction);
    float3 Color = SampleEnvironment(Direction, 0.0f);
    Color = ACESFilm(Color);
    Color = LinearToSrgb(Color);
    return float4(Color, 1.0f);
}
