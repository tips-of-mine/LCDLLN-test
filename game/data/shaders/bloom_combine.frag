#version 450

// Bloom combine pass (M08.2). SceneColor_HDR + bloom * intensity → HDR output (before tonemap).

layout(location = 0) in vec2 inUV;

layout(set = 0, binding = 0) uniform sampler2D texSceneColorHDR;
layout(set = 0, binding = 1) uniform sampler2D texBloom;

layout(push_constant) uniform PushConstants
{
    float intensity;
} pc;

layout(location = 0) out vec4 outHDR;

// Garde HDR (03/12/2026) : un pixel NaN ou infini (reflet spéculaire hors de la
// plage du R16F, typiquement un cristal lisse près d'une lumière ponctuelle)
// était étalé par la chaîne de bloom en grands carrés blancs arrondis
// (« taches blanches » de l'Oracle). NaN -> 0, puis borné à kHdrMax.
const float kHdrMax = 30000.0;
vec3 SanitizeHdr(vec3 c)
{
    c = mix(c, vec3(0.0), isnan(c));
    return clamp(c, vec3(0.0), vec3(kHdrMax));
}

void main()
{
    vec3 scene = texture(texSceneColorHDR, inUV).rgb;
    vec3 bloom = texture(texBloom, inUV).rgb;
    outHDR = vec4(SanitizeHdr(scene + bloom * pc.intensity), 1.0);
}
