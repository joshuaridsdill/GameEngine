// Toon shading. Override the band count from C++: LoadShader("shaders/toon.shader", {{"BANDS", "5"}})
#ifndef BANDS
#define BANDS 3
#endif
#include "common.hlsli"

#shader vertex
PSIn VSMain(VSIn i) { return StandardVertex(i); }

#shader pixel ToonPS
float4 ToonPS(PSIn i) : SV_TARGET {
    float4 c = i.col;
    if (params.x > 0.5) {
        float d = saturate(dot(normalize(i.nrm), normalize(kLightDir)));
        d = floor(d * BANDS + 0.5) / BANDS;
        c.rgb *= 0.2 + 0.8 * d;
    }
    return c;
}
