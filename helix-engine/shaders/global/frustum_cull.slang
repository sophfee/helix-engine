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
    uint *indices;
    uint vertexCount;
    uint indexCount;
    float4 localBoundsMin;
    float4 localBoundsMax;
}

struct DrawParams
{
    Mesh *mesh;
    void *material; // We don't care here.
    float4x4 modelMatrix;
    float3x4 normalMatrix;
}

struct DrawList
{
    DrawParams drawParams[256];
    uint drawParamCount;
    uint visibleDrawCount;
    uint visibleDrawIds[256];
}

struct PushConstants
{
    DrawList *drawList;

    float4x4 viewProjectionMatrix;
    float4x4 inverseViewProjectionMatrix;

    float4x4 viewMatrix;
    float4x4 inverseViewMatrix;

    float4x4 projectionMatrix;
    float4x4 inverseProjectionMatrix;
}

groupshared Atomic<uint> visibleDrawCount;
groupshared uint visibleDrawIds[32];

[shader("compute")]
[numthreads(32, 1, 1)]
void main(uniform PushConstants *pc, in uint3 dispatchThreadId: SV_DispatchThreadID, in uint3 groupThreadId: SV_GroupThreadID)
{
    DrawParams dp = pc->drawList->drawParams[dispatchThreadId.x];
    bool groupLeader = groupThreadId.x == 0;
    if (groupLeader)
        visibleDrawCount = 0;
    GroupMemoryBarrierWithGroupSync();
	
    // Perform frustum culling here.
    // For simplicity, let's assume all draws are visible.
    uint drawId = dispatchThreadId.x;
    if (drawId < pc->drawList->drawParamCount)
    {
        uint index = AtomicAdd(visibleDrawCount, 1);
        visibleDrawIds[index] = drawId;
    }
}