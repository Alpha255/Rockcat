#include "Shaders/Definitions.hlsli"
#include "Shaders/SceneEnvironment.hlsli"

// Based on Unreal Engine's BRDF.ush / ShadingModels.ush (DefaultLitBxDF, SpecularGGX,
// Diffuse_Lambert, Vis_SmithJointApprox, EnvBRDFApproxLazarov) and GammaCorrectionCommon.ush.
// The preview uses the same metallic/roughness workflow, with an analytic studio environment in
// place of a sky-light capture.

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

VK_BINDING(0, 0) Texture2D BaseColorTexture : register(t0);
VK_BINDING(1, 0) SamplerState LinearSampler : register(s0);
VK_BINDING(2, 0) Texture2D NormalTexture : register(t1);
VK_BINDING(3, 0) Texture2D MetallicRoughnessTexture : register(t2);
VK_BINDING(4, 0) Texture2D EmissiveTexture : register(t3);
VK_BINDING(5, 0) Texture2D AmbientOcclusionTexture : register(t4);

VK_BINDING(6, 0)
cbuffer MaterialConstants : register(b0)
{
    /// x: roughness factor, y: metallic factor, z: normal strength, w: occlusion strength.
    float4 MaterialParams0;
    /// xyz: emissive factor, w: alpha cutoff.
    float4 MaterialParams1;
    /// x: normal, y: metal-roughness, z: emissive, w: ambient occlusion texture present.
    uint4 MaterialFlags;
};

static const float PreviewPi = 3.14159265359f;

float Pow4(float Value)
{
    float Square = Value * Value;
    return Square * Square;
}

float Pow5(float Value)
{
    float Square = Value * Value;
    return Square * Square * Value;
}

float3 Pow5(float3 Value)
{
    float3 Square = Value * Value;
    return Square * Square * Value;
}

float D_GGX(float Alpha2, float NoH)
{
    float Denominator = (NoH * Alpha2 - NoH) * NoH + 1.0f;
    return Alpha2 / (PreviewPi * Denominator * Denominator);
}

// Approximation of the joint Smith term for GGX, from UE BRDF.ush.
float Vis_SmithJointApprox(float Alpha2, float NoV, float NoL)
{
    float Alpha = sqrt(Alpha2);
    float SmithV = NoL * (NoV * (1.0f - Alpha) + Alpha);
    float SmithL = NoV * (NoL * (1.0f - Alpha) + Alpha);
    return 0.5f / max(SmithV + SmithL, 1.0e-5f);
}

float3 F_Schlick(float3 SpecularColor, float VoH)
{
    float Fc = Pow5(1.0f - VoH);
    float F90 = saturate(50.0f * SpecularColor.g);
    return F90 * Fc + (1.0f - Fc) * SpecularColor;
}

float3 Diffuse_Lambert(float3 DiffuseColor)
{
    return DiffuseColor * (1.0f / PreviewPi);
}

// [Burley 2012, "Physically-Based Shading at Disney"], from UE BRDF.ush.
float3 Diffuse_Burley(float3 DiffuseColor, float Roughness, float NoV, float NoL, float VoH)
{
    float FD90 = 0.5f + 2.0f * VoH * VoH * Roughness;
    float FdV = 1.0f + (FD90 - 1.0f) * Pow5(1.0f - NoV);
    float FdL = 1.0f + (FD90 - 1.0f) * Pow5(1.0f - NoL);
    return DiffuseColor * ((1.0f / PreviewPi) * FdV * FdL);
}

float2 EnvBRDFApproxLazarov(float Roughness, float NoV)
{
    const float4 C0 = float4(-1.0f, -0.0275f, -0.572f, 0.022f);
    const float4 C1 = float4(1.0f, 0.0425f, 1.04f, -0.04f);
    float4 R = Roughness * C0 + C1;
    float A004 = min(R.x * R.x, exp2(-9.28f * NoV)) * R.x + R.y;
    return float2(-1.04f, 1.04f) * A004 + R.zw;
}

float3 EnvBRDFApprox(float3 SpecularColor, float Roughness, float NoV)
{
    float2 AB = EnvBRDFApproxLazarov(Roughness, NoV);
    float F90 = saturate(50.0f * SpecularColor.g);
    return SpecularColor * AB.x + F90 * AB.y;
}

float GetSpecularOcclusion(float NoV, float RoughnessSquared, float AO)
{
    return saturate(pow(NoV + AO, RoughnessSquared) - 1.0f + AO);
}

// UE GammaCorrectionCommon.ush: sRGB encoding is also used to recover raw texel values from
// non-color maps that were imported through the sRGB texture path (JPEG/PNG normal and ORM maps).
float3 LinearToSrgb(float3 LinearColor)
{
    return min(LinearColor * 12.92f, pow(max(LinearColor, 0.00313067f), 1.0f / 2.4f) * 1.055f - 0.055f);
}

float3 SampleNonColorTexture(Texture2D Texture, float2 UV)
{
    return LinearToSrgb(Texture.Sample(LinearSampler, UV).rgb);
}

float3x3 BuildTangentBasis(float3 Normal, float3 WorldPosition, float2 UV)
{
    float3 PositionDerivativeX = ddx(WorldPosition);
    float3 PositionDerivativeY = ddy(WorldPosition);
    float2 UVDerivativeX = ddx(UV);
    float2 UVDerivativeY = ddy(UV);

    float3 TangentPerp = cross(PositionDerivativeY, Normal);
    float3 BitangentPerp = cross(Normal, PositionDerivativeX);
    float3 Tangent = TangentPerp * UVDerivativeX.x + BitangentPerp * UVDerivativeY.x;
    float3 Bitangent = TangentPerp * UVDerivativeX.y + BitangentPerp * UVDerivativeY.y;
    float InverseMaximum = rsqrt(max(dot(Tangent, Tangent), dot(Bitangent, Bitangent)));
    Tangent *= InverseMaximum;
    Bitangent *= InverseMaximum;
    return float3x3(Tangent, Bitangent, Normal);
}

// Analytic studio sky approximating the prefiltered environment of UE's reflection captures.
float3 EvaluateDirectionalLight(
    float3 LightDirection,
    float3 LightColor,
    float3 BaseColor,
    float3 SpecularColor,
    float Roughness,
    float Metallic,
    float3 Normal,
    float3 View)
{
    float3 L = normalize(LightDirection);
    float NoL = saturate(dot(Normal, L));
    if (NoL <= 0.0f)
    {
        return float3(0.0f, 0.0f, 0.0f);
    }

    float3 H = normalize(View + L);
    float NoV = saturate(dot(Normal, View));
    float NoH = saturate(dot(Normal, H));
    float VoH = saturate(dot(View, H));
    float Alpha2 = Pow4(Roughness);

    float D = D_GGX(Alpha2, NoH);
    float Vis = Vis_SmithJointApprox(Alpha2, NoV, NoL);
    float3 F = F_Schlick(SpecularColor, VoH);
    float3 Specular = D * Vis * F;

    float3 DiffuseColor = BaseColor * (1.0f - Metallic);
    float3 Diffuse = Diffuse_Burley(DiffuseColor, Roughness, NoV, NoL, VoH);
    float3 EnergyConservingDiffuse = Diffuse * (1.0f - F);
    float3 Radiance = EnergyConservingDiffuse + Specular;

    return Radiance * NoL * LightColor;
}

float3 ACESFilm(float3 Color)
{
    const float A = 2.51f;
    const float B = 0.03f;
    const float C = 2.43f;
    const float D = 0.59f;
    const float E = 0.14f;
    return saturate((Color * (A * Color + B)) / (Color * (C * Color + D) + E));
}

float4 main(PSInput Input) : SV_TARGET
{
    const float3 N0 = normalize(Input.WorldNormal);
    const float3 V = normalize(C.Model3.xyz - Input.WorldPosition);
    const float NoV = saturate(dot(N0, V));

    float4 BaseColorSample = BaseColorTexture.Sample(LinearSampler, Input.UV);
    float3 BaseColor = BaseColorSample.rgb * Input.Color.rgb;
    float Alpha = BaseColorSample.a * Input.Color.a;

    /// x: normal, y: metal-roughness, z: emissive, w: ambient occlusion.
    uint Flags = MaterialFlags.x;
    float3 PackedMetalRoughness = float3(1.0f, 1.0f, 1.0f);
    if ((Flags & (1u << 1u)) != 0u)
    {
        PackedMetalRoughness = SampleNonColorTexture(MetallicRoughnessTexture, Input.UV);
    }

    float Roughness = clamp(MaterialParams0.x * PackedMetalRoughness.g, 0.045f, 1.0f);
    float Metallic = clamp(MaterialParams0.y * PackedMetalRoughness.b, 0.0f, 1.0f);

    float3 Normal = N0;
    if ((Flags & (1u << 0u)) != 0u)
    {
        float3 TangentNormal = SampleNonColorTexture(NormalTexture, Input.UV) * 2.0f - 1.0f;
        /// UV was flipped on import (top-left origin), so the tangent-space green axis follows -bitangent.
        TangentNormal.y = -TangentNormal.y;
        TangentNormal.xy *= MaterialParams0.z;
        TangentNormal = normalize(TangentNormal);
        float3x3 TangentBasis = BuildTangentBasis(N0, Input.WorldPosition, Input.UV);
        Normal = normalize(mul(TangentNormal, TangentBasis));
    }

    float3 SpecularColor = lerp(float3(0.04f, 0.04f, 0.04f), BaseColor, Metallic);

    float3 Color = float3(0.0f, 0.0f, 0.0f);

    /// Three-point preview lighting: a warm key, a cool fill, and a subtle overhead/rim light.
    Color += EvaluateDirectionalLight(normalize(float3(0.35f, 0.80f, 0.45f)), float3(1.00f, 0.96f, 0.90f) * 3.0f,
        BaseColor, SpecularColor, Roughness, Metallic, Normal, V);
    Color += EvaluateDirectionalLight(normalize(float3(-0.55f, 0.35f, -0.50f)), float3(0.55f, 0.68f, 0.90f) * 0.9f,
        BaseColor, SpecularColor, Roughness, Metallic, Normal, V);
    Color += EvaluateDirectionalLight(normalize(float3(-0.20f, 0.65f, -0.72f)), float3(0.85f, 0.90f, 1.00f) * 1.1f,
        BaseColor, SpecularColor, Roughness, Metallic, Normal, V);

    float3 ReflectionDirection = reflect(-V, Normal);
    float3 EnvironmentReflection = SampleEnvironment(ReflectionDirection, Roughness);
    float3 SpecularIBL = EnvBRDFApprox(SpecularColor, Roughness, saturate(dot(Normal, V))) * EnvironmentReflection;
    float3 DiffuseIBL = SampleSkyIrradiance(Normal) * BaseColor * (1.0f - Metallic);

    float AmbientOcclusion = 1.0f;
    if ((Flags & (1u << 3u)) != 0u)
    {
        float OcclusionSample = SampleNonColorTexture(AmbientOcclusionTexture, Input.UV).r;
        AmbientOcclusion = lerp(1.0f, OcclusionSample, MaterialParams0.w);
    }
    else if ((Flags & (1u << 1u)) != 0u)
    {
        AmbientOcclusion = lerp(1.0f, PackedMetalRoughness.r, MaterialParams0.w);
    }

    float NoVForIBL = saturate(dot(Normal, V));
    float SpecularOcclusion = GetSpecularOcclusion(NoVForIBL, Roughness * Roughness, AmbientOcclusion);
    Color += DiffuseIBL * AmbientOcclusion + SpecularIBL * SpecularOcclusion;

    if ((Flags & (1u << 2u)) != 0u)
    {
        Color += EmissiveTexture.Sample(LinearSampler, Input.UV).rgb * MaterialParams1.rgb;
    }
    else
    {
        Color += MaterialParams1.rgb;
    }

    if (MaterialParams1.w > 0.0f)
    {
        clip(Alpha - MaterialParams1.w);
    }

    const float Exposure = 1.0f;
    Color = ACESFilm(Color * Exposure);
    Color = LinearToSrgb(Color);
    return float4(Color, 1.0f);
}
