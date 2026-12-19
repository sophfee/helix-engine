namespace Helix
{
struct GpuVertex
{
    float3 position;
    float3 normal;
    float2 uv;
    float4 tangent;
    float4 color;
};

struct GpuMaterial
{
    Sampler2D.Handle albedo;
    Sampler2D.Handle normal;
    Sampler2D.Handle metallicRoughness;
};

struct GpuMesh
{
    GpuMaterial *material;
    GpuVertex *vertices;
    uint32_t *indices;
    uint32_t indexCount;
};

struct GpuMeshArray
{
    uint32_t meshCount;
    uint32_t padding;
    GpuMesh *meshes[];
};

struct GpuDrawBatchItem
{
    float4x4 modelMatrix;
    float3x4 normalMatrix;
    float2 padding;
    GpuMeshArray *meshArray;
}

struct DrawIndirectCommand
{
    uint32_t vertexCount;
    uint32_t instanceCount;
    uint32_t firstVertex;
    uint32_t firstInstance;
}

struct GpuDrawBatch
{
    DrawIndirectCommand commands[16384];
    GpuDrawBatchItem items[1024];
    uint2 drawIDtoDrawBatchAndMeshArray[16384];
    uint32_t itemCount;
}
}
