#version 450
// M07.3: prevViewProj + viewProj for motion vectors (velocity = currNDC - prevNDC).
// M09.3: instance matrix (binding 1) for instanced draws; use identity for single draw.
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in vec4 inColor;        // COLOR_0 (vertex color des props nature)
layout(location = 4) in vec4 instanceRow0;
layout(location = 5) in vec4 instanceRow1;
layout(location = 6) in vec4 instanceRow2;
layout(location = 7) in vec4 instanceRow3;

layout(push_constant) uniform PushConstants {
	mat4 prevViewProj;  // 0..63
	mat4 viewProj;      // 64..127
	uint materialIndex;
	uint _pad0;        // fade (lu par le fragment shader)
	uint clothTime;    // tissus au vent : bits de (temps + 1), 0 = lot immobile (ClothWind.h)
	uint clothWind;    // tissus au vent : angle 16 bits | force en millièmes << 16
} pc;

layout(location = 0) out vec3 vNormal;
layout(location = 1) out vec2 vUv;
layout(location = 2) out vec4 vPrevClip;
layout(location = 3) out vec4 vCurrClip;
layout(location = 4) out vec4 vColor;
layout(location = 5) out vec3 vWorldPos; // position MONDE (pour la base TBN cotangente du frag)

// Playtest ORA-01/02 (12/12/2026) — étoffes au vent. Déplacement MONDE d'un sommet de
// poids w (0 = attaché, 1 = bord libre) au temps t : battement le long de l'axe n (axe Z
// local de l'instance : convention des meshes d'étoffe, dont le plan est X-Y glTF ; les
// deux faces d'une étoffe double bougent ainsi ensemble), ondes qui descendent le tissu,
// et poussée horizontale dans le sens du vent.
// phase : décalage propre à l'instance (pas de bannières qui battent à l'unisson).
// localPos : position objet (fait courir l'onde le long du tissu).
vec3 clothSway(float t, float w, vec3 n, vec2 windDir, float strength, float phase, vec3 localPos)
{
	float s = clamp(strength, 0.0, 4.0);
	if (s <= 0.0) return vec3(0.0); // render.wind.cloth_strength = 0 : étoffes immobiles
	float wave = sin(t * (2.6 + 0.5 * s) + phase - localPos.y * 2.4 + localPos.x * 1.7)
	           + 0.45 * sin(t * (5.3 + 0.7 * s) + phase * 1.7 - localPos.y * 4.1);
	// Battement (m, au bord libre) : ≈ 10 cm par brise, plus fort sous la tempête. La poussée
	// reste ≤ 16 cm : l'étoffe des bannières sur mât ne traverse pas le poteau.
	float flutter = 0.10 * (0.6 + 0.4 * min(s, 3.0)) * wave;
	float lean = (0.08 + 0.04 * min(s, 2.0)) * (0.75 + 0.25 * sin(t * 0.9 + phase));
	vec3 nn = length(n) > 1e-4 ? normalize(n) : vec3(0.0);
	return w * (nn * flutter + vec3(windDir.x, 0.0, windDir.y) * lean);
}

void main() {
	mat4 instanceMatrix = mat4(instanceRow0, instanceRow1, instanceRow2, instanceRow3);
	vec4 worldPos = instanceMatrix * vec4(inPosition, 1.0);
	vec4 prevWorldPos = worldPos;
	float clothW = 1.0 - clamp(inColor.a, 0.0, 1.0);
	if (pc.clothTime != 0u && clothW > 0.0)
	{
		float t = uintBitsToFloat(pc.clothTime) - 1.0;
		float ang = float(pc.clothWind & 0xFFFFu) / 65535.0 * 6.28318530718;
		float strength = float(pc.clothWind >> 16) / 1000.0;
		vec2 windDir = vec2(cos(ang), sin(ang));
		vec3 n = mat3(instanceMatrix) * vec3(0.0, 0.0, 1.0);
		float phase = dot(instanceRow3.xz, vec2(0.37, 0.61));
		worldPos.xyz += clothSway(t, clothW, n, windDir, strength, phase, inPosition);
		// Position de la frame précédente (horloge de l'eau : 1/60 s par frame) pour des
		// vecteurs de mouvement justes (TAA sans traînée).
		prevWorldPos.xyz += clothSway(t - 1.0 / 60.0, clothW, n, windDir, strength, phase, inPosition);
	}
	vec4 prevClip = pc.prevViewProj * prevWorldPos;
	vec4 currClip = pc.viewProj * worldPos;
	gl_Position = currClip;
	// Normale en espace MONDE : mat3(instanceMatrix) applique la rotation (+
	// échelle uniforme, sans incidence après normalize côté frag). Corrige les
	// props TOURNÉS (yaw) dont la normale objet était auparavant écrite telle
	// quelle dans le GBuffer monde. Indispensable aussi à la base TBN du frag.
	vNormal = mat3(instanceMatrix) * inNormal;
	vUv = inUv;
	vPrevClip = prevClip;
	vCurrClip = currClip;
	vColor = inColor;
	vWorldPos = worldPos.xyz;
}
