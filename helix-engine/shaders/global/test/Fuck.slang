//import helix;

struct InVtx
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float4 tangent : TANGENT;
};

struct InPix
{
    float3 position : SV_Position;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float4 tangent : TANGENT;
};

struct ModelMatrixData {
    float4x4 modelMatrix;
    float4x4 normalMatrix;
}
uniform float4x4 poopSpray;
uniform float floatingVariable;


uniform Texture2D myTexture1 : ALBEDO_TEXTURE;
uniform Texture2D myTexture2 : NORMAL_TEXTURE;
uniform Texture2D myTexture3 : ROUGHNESS_TEXTURE;

uniform int iGuessAnIntegerToo;

[shader("vertex")]
InPix main(uniform ModelMatrixData* m : MODEL_MATRIX, in InVtx input)
{
    InPix output;
    output.position = mul(m->modelMatrix, float4(input.position, 1.0)).xyz;
    output.normal = mul(m->normalMatrix, float4(input.normal, 0.0)).xyz;
    output.uv = input.uv;
    output.tangent = input.tangent;
    return output;
}

[shader("pixel")]
float4 main(uniform ModelMatrixData* m : MODEL_MATRIX, in InPix input)
    : SV_Target<0>
{
    return float4(mul(m->normalMatrix, float4(input.normal, 0.0)).rgb, 1.0);
}
