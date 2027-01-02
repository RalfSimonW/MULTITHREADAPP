cbuffer SceneConstants : register(b0)
{
    float  angle;

    float2 translation;
    float  translationPadding;

    float2 scale;
    float2 scalePadding;
};

struct VSInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
};

struct VSOutput
{
    float4 position : SV_Position;
    float3 normal : NORMAL;
};

VSOutput main(VSInput input)
{
    float s = sin(angle);
    float c = cos(angle);

    float2 scaled = input.position.xy * scale;
    float2 rotated = float2(
        scaled.x * c - scaled.y * s,
        scaled.x * s + scaled.y * c);

    VSOutput output;
    output.position = float4(rotated + translation, input.position.z, 1.0);
    output.normal = input.normal;
    return output;
}
