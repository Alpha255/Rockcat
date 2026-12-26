#ifndef __INCLUDE_SCENE_ENVIRONMENT_HLSLI__
#define __INCLUDE_SCENE_ENVIRONMENT_HLSLI__

// Analytic studio environment shared by the PBR surface shader and the sky pass. It stands in for
// UE's captured sky light/reflection environment until a real cubemap capture is available.

float3 SampleEnvironment(float3 Direction, float Roughness)
{
    float Up = saturate(Direction.y * 0.5f + 0.5f);
    float3 Ground = float3(0.070f, 0.065f, 0.060f);
    float3 Horizon = float3(0.48f, 0.52f, 0.58f);
    float3 Zenith = float3(0.28f, 0.37f, 0.52f);
    float3 Sky = lerp(Horizon, Zenith, smoothstep(0.45f, 0.95f, Up));
    float3 Environment = lerp(Ground, Sky, smoothstep(0.28f, 0.62f, Up));

    float3 KeyDirection = normalize(float3(0.35f, 0.80f, 0.45f));
    float3 FillDirection = normalize(float3(-0.55f, 0.35f, -0.50f));
    float KeyPower = lerp(120.0f, 3.0f, Roughness);
    float FillPower = lerp(70.0f, 2.0f, Roughness);
    float KeyLobe = pow(saturate(dot(Direction, KeyDirection)), KeyPower);
    float FillLobe = pow(saturate(dot(Direction, FillDirection)), FillPower);
    Environment += float3(1.0f, 0.95f, 0.88f) * KeyLobe * lerp(8.0f, 0.50f, Roughness);
    Environment += float3(0.55f, 0.68f, 0.90f) * FillLobe * lerp(2.5f, 0.20f, Roughness);

    const float3 AverageEnvironment = float3(0.22f, 0.24f, 0.28f);
    Environment = lerp(Environment, AverageEnvironment, Roughness * Roughness * 0.4f);
    return Environment;
}

float3 SampleSkyIrradiance(float3 Normal)
{
    float Up = saturate(Normal.y * 0.5f + 0.5f);
    float3 GroundBounce = float3(0.080f, 0.076f, 0.072f);
    float3 SkyColor = float3(0.46f, 0.52f, 0.62f);
    return lerp(GroundBounce, SkyColor, smoothstep(0.25f, 0.85f, Up));
}

#endif
