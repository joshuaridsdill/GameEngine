// Shared by engine shaders. The constant buffer and vertex format are fixed by the engine for now.
cbuffer PerDraw : register(b0) {
    row_major float4x4 viewProj;
    row_major float4x4 world;
    float4 tint;
    float4 params;   // x = lit (1 when the draw wants lighting)
};

struct VSIn { float3 pos : POSITION; float3 nrm : NORMAL; float4 col : COLOR; };
struct PSIn { float4 pos : SV_POSITION; float3 nrm : NORMAL; float4 col : COLOR; };

static const float3 kLightDir = float3(0.4, 0.8, -0.5);

PSIn StandardVertex(VSIn i) {
    PSIn o;
    float4 wp = mul(float4(i.pos, 1), world);
    o.pos = mul(wp, viewProj);
    o.nrm = mul(i.nrm, (float3x3)world);
    o.col = i.col * tint;
    return o;
}
