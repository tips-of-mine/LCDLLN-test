#version 450

// Bloom upsample pass (M08.2). Échantillonne le mip plus petit avec un filtre
// TENTE 3x3 (Jimenez/COD) : halo lisse sans aliasing.
// 04/12/2026 — sortie = mélange(BloomDown du même niveau, tente du mip plus petit),
// écrite en entier (plus de blend additif sur une image jamais effacée, qui
// accumulait le bloom d'une frame à l'autre : taches blanches figées de l'Oracle).
// Somme des poids = 1 sur toute la chaîne : le bloom reste borné.

layout(location = 0) in vec2 inUV;

layout(set = 0, binding = 0) uniform sampler2D texBloomMip;
layout(set = 0, binding = 1) uniform sampler2D texBloomDown; // BloomDown du même niveau

// Part du halo large (mips plus petits) face au niveau courant.
const float kUpsampleBlend = 0.6;

layout(location = 0) out vec4 outBloom;

void main()
{
    vec2 texelSize = 1.0 / vec2(textureSize(texBloomMip, 0));
    float dx = texelSize.x;
    float dy = texelSize.y;

    // Noyau tente 3x3 : centre 4, arêtes 2, coins 1 (somme = 16).
    vec3 s  = texture(texBloomMip, inUV + vec2(-dx,  dy)).rgb * 1.0;
    s      += texture(texBloomMip, inUV + vec2( 0.0, dy)).rgb * 2.0;
    s      += texture(texBloomMip, inUV + vec2( dx,  dy)).rgb * 1.0;
    s      += texture(texBloomMip, inUV + vec2(-dx,  0.0)).rgb * 2.0;
    s      += texture(texBloomMip, inUV).rgb               * 4.0;
    s      += texture(texBloomMip, inUV + vec2( dx,  0.0)).rgb * 2.0;
    s      += texture(texBloomMip, inUV + vec2(-dx, -dy)).rgb * 1.0;
    s      += texture(texBloomMip, inUV + vec2( 0.0,-dy)).rgb * 2.0;
    s      += texture(texBloomMip, inUV + vec2( dx, -dy)).rgb * 1.0;
    s      *= (1.0 / 16.0);

    vec3 down = texture(texBloomDown, inUV).rgb;
    outBloom = vec4(mix(down, s, kUpsampleBlend), 1.0);
}
