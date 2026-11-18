struct AABB {
    float3 min;
    float3 max;

    float3 center() {
        return (min + max) * 0.5;
    }

    float3 extents() {
        return (max - min) * 0.5;
    }

    AABB transform(float4x4 matrix) {
        AABB result;
        float3 c = center();
        float3 e = extents();
        float3 newC = mul(matrix, float4(c, 1.0)).xyz;
        float3 newE = abs(mul(matrix, float4(e, 0.0)).xyz);
        result.min = newC - newE;
        result.max = newC + newE;
        return result;
    }
}