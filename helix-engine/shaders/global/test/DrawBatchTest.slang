#include "../PushConstant.slang"

using namespace Helix;

struct VertexOutput
{
    float4 position : SV_Position;
    float3 normal : Normal;
    float2 uv : UV0;
    float4 tangent : Tangent;
    float3 color : Color;

    uint2 batchMesh : BatchMesh;
    uint drawID : DrawID;
};

float3 RandomColorFromIndex(uint index)
{
    // Mix the index into 3 separate seeds
    uint3 v = uint3(index, index * 1664525u + 1013904223u, index * 22695477u + 1u);

    // PCG-3D hash steps
    v = v * 1664525u + 1013904223u;
    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;

    v ^= v >> 16u;

    v.x += v.y * v.z;
    v.y += v.z * v.x;
    v.z += v.x * v.y;

    // Convert top 24 bits to [0, 1] float
    return float3(v >> 8) * (1.0 / 16777216.0);
}

[shader("vertex")]
VertexOutput main(in uint drawID : SV_DrawIndex, in uint vertexID: SV_VertexID)
{
    uint2 batchAndMesh = pc.drawBatchItem.drawIDtoDrawBatchAndMeshArray[drawID];
    uint batchID = batchAndMesh.x;
    uint meshID = batchAndMesh.y;
    GpuDrawBatchItem item = pc.drawBatchItem.items[batchID];
    GpuVertex *vertices = item.meshArray->meshes[meshID].vertices;
    uint32_t *indices = item.meshArray->meshes[meshID].indices;
    GpuVertex vertex = vertices[indices[vertexID]];
// 
// #define AHHHH
#ifndef AHHHH
    VertexOutput output;
    output.position = mul(pc.scene.camera.projectionMatrix, mul(pc.scene.camera.viewMatrix, mul(item.modelMatrix, float4(vertex.position, 1))));
    output.normal = mul(pc.scene.camera.viewMatrix, mul(item.modelMatrix, float4(vertex.normal, 0))).xyz;
    output.uv = vertex.uv;
    output.tangent = vertex.tangent;
    output.color = RandomColorFromIndex(drawID);
    output.batchMesh = batchAndMesh;
    output.drawID = drawID;
#else
    VertexOutput output;
    output.position = float4(0,0,0,1);
    output.normal = float3(0,0,1);
    output.uv = float2(0,0);
    output.tangent = float4(1,0,0,1);
#endif
    return output;
}


[shader("pixel")]
float4 main(in VertexOutput vtx) : SV_Target<0>
{
    uint2 batchMesh = vtx.batchMesh;
    uint batch = batchMesh.x;
    uint mesh = batchMesh.y;
    float4 color = pc.drawBatchItem[batch].items[vtx.drawID].meshArray->meshes[mesh].material->albedo.Sample(vtx.uv);
    return color;
}