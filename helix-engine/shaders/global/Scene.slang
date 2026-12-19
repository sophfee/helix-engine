namespace Helix
{
struct Camera
{
    float4x4 viewMatrix;
    float4x4 projectionMatrix;
    float4x4 viewProjectionMatrix;
    float4x4 inverseViewMatrix;
    float4x4 inverseProjectionMatrix;
    float4x4 inverseViewProjectionMatrix;
    float4 position;
}

struct Scene
{
    Camera camera;
    float time;
}
}
