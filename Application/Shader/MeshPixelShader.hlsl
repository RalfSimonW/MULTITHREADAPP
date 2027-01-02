struct PSInput
{
    float4 position : SV_Position;
    float3 normal : NORMAL;
};

float4 main(PSInput input) : SV_Target
{
    float3 normal = normalize(input.normal);
    return float4(abs(normal), 1.0);
}
