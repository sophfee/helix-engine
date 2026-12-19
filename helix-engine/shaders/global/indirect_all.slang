struct VertexOutput
{
    float4 position : SV_Position;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float4 tangent : TANGENT;
    float3 worldPosition : WORLDPOS;
    uint drawID : DRAWID;
}

struct Vertex
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float4 color : COLOR;
    float2 uv : TEXCOORD0;
}

struct Mesh
{
    Vertex *vertices;
    uint vertexCount;
    uint *indices;
    uint indexCount;
}

struct Material
{
    Texture2D diffuseTexture;
    Texture2D normalTexture;
    Texture2D roughMetalTexture;
    Texture2D emissiveTexture;
    SamplerState.Handle sampler;
}

struct DrawParams
{
    Mesh *mesh;
    uint2 dummySpace; // Used later.
    float4x4 modelMatrix;
    float3x4 normalMatrix;
}

struct PushConstants
{
    DrawParams *drawParams;
    uint drawParamCount;

    float4x4 viewProjectionMatrix;
    float4x4 inverseViewProjectionMatrix;

    float4x4 viewMatrix;
    float4x4 inverseViewMatrix;

    float4x4 projectionMatrix;
    float4x4 inverseProjectionMatrix;
}

extension float3x4
{
    [ForceInline]
    float4x4 toFloat4x4(float3x4 m)
    {
        return float4x4(
            m[0], m[1], m[2],
            float4(0, 0, 0, 1));
    }
}

[shader("vertex")]
VertexOutput main(uniform PushConstants *pc, in uint drawId: SV_DrawIndex, in uint instanceId: SV_InstanceID, in uint vertexId: SV_VertexID)
{
    VertexOutput output;

    DrawParams *drawParams = &pc->drawParams[drawId];
    Mesh *mesh = drawParams->mesh;

    Vertex vertex = mesh->vertices[vertexId];

    float4 worldPosition = mul(drawParams->modelMatrix, float4(vertex.position, 1.0));

    output.position = mul(pc->viewProjectionMatrix, worldPosition);
    output.normal = mul(drawParams->normalMatrix, float4(vertex.normal, 0.0)).xyz;
    output.uv = vertex.uv;
    output.tangent = vertex.tangent;
    output.worldPosition = worldPosition.xyz;
    output.drawID = drawId;

    return output;
}

struct FragmentOutput
{
    float4 color : SV_Target<0>;
}

[shader("fragment")]
FragmentOutput main(uniform PushConstants *pc, in VertexOutput input)
{
    FragmentOutput output;

    DrawParams *param = &pc->drawParams[input.drawID];
    output.color = param->material->diffuseTexture.Sample(param->material->sampler, input.uv);

    return output;
}
