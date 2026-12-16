// Default engine shader: vertex color * tint, simple directional light on lit draws (3D).
#include "common.hlsli"

#shader vertex
PSIn VSMain(VSIn i) { return StandardVertex(i); }

#shader pixel
float4 PSMain(PSIn i) : SV_TARGET {
    float4 c = i.col;
    if (params.x > 0.5) {
        float d = saturate(dot(normalize(i.nrm), normalize(kLightDir)));
        c.rgb *= 0.25 + 0.75 * d;
    }
    return c;
}
