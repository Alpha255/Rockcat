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

struct VSOutput
{
    float4 Position : SV_POSITION;
    VK_LOCATION(0) float3 Direction : TEXCOORD0;
};

// Fullscreen triangle generated from SV_VertexID; Col0/Col1/Col2 carry the camera right/up/forward
// basis scaled for the current projection.
VSOutput main(uint VertexID : SV_VertexID)
{
    float2 Clip;
    Clip.x = (VertexID == 1u) ? 3.0f : -1.0f;
    Clip.y = (VertexID == 2u) ? 3.0f : -1.0f;

    VSOutput Output;
    Output.Position = float4(Clip, 1.0f, 1.0f);
    Output.Direction = C.Col2.xyz + C.Col0.xyz * Clip.x + C.Col1.xyz * (-Clip.y);
    return Output;
}
