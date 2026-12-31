// Turns the light of a scene into colors that a monitor can show.

#type vertex
#include "Fullscreen.glsl"

#type fragment
#include "Color.glsl"

layout(std140, binding = 0) uniform Settings
{
	float u_Exposure;
	float u_Bloom; // How much light spreads around bright things
	uint u_ToneMapping;
};

layout(binding = 0) uniform sampler2D u_Scene;
layout(binding = 1) uniform sampler2D u_BloomImage;

layout(location = 0) in vec2 v_UV;
layout(location = 0) out vec4 o_Color;

// A film-like curve with strong contrast (ACES, in the version of Stephen Hill). Very bright
// colors become white.
vec3 ToneMapFilm(vec3 color)
{
	const mat3 toCurve = mat3(
		0.59719, 0.07600, 0.02840,
		0.35458, 0.90834, 0.13383,
		0.04823, 0.01566, 0.83777);
	const mat3 fromCurve = mat3(
		1.60475, -0.10208, -0.00327,
		-0.53108, 1.10813, -0.07276,
		-0.07367, -0.00605, 1.07602);
	// Without this factor, colors of medium brightness would become darker.
	color = toCurve * (color / 0.6);
	vec3 a = color * (color + 0.0245786) - 0.000090537;
	vec3 b = color * (0.983729 * color + 0.4329510) + 0.238081;
	return clamp(fromCurve * (a / b), 0.0, 1.0);
}

// Keeps the colors of materials as they are and changes only the brightest part (Khronos PBR Neutral).
vec3 ToneMapNeutral(vec3 color)
{
	const float start = 0.8 - 0.04;
	const float desaturation = 0.15;
	float low = min(color.r, min(color.g, color.b));
	float offset = low < 0.08 ? low - 6.25 * low * low : 0.04;
	color -= offset;
	float peak = max(color.r, max(color.g, color.b));
	if (peak < start)
		return color;
	float range = 1.0 - start;
	float newPeak = 1.0 - range * range / (peak + range - start);
	color *= newPeak / peak;
	float gray = 1.0 - 1.0 / (desaturation * (peak - newPeak) + 1.0);
	return mix(color, vec3(newPeak), gray);
}

void main()
{
	vec3 color = textureLod(u_Scene, v_UV, 0.0).rgb;
	if (u_Bloom > 0.0)
		color = mix(color, textureLod(u_BloomImage, v_UV, 0.0).rgb, u_Bloom);
	color *= u_Exposure;
	if (u_ToneMapping == 1u)
		color = ToneMapFilm(color);
	else if (u_ToneMapping == 2u)
		color = ToneMapNeutral(color);
	color = clamp(color, 0.0, 1.0);

#ifdef WRITE_SRGB
	color = LinearToSrgb(color);
	// 8 bits per channel are too few for smooth skies. Noise hides the steps between colors.
	color += (GetPixelNoise(gl_FragCoord.xy) - 0.5) / 255.0;
#endif
	o_Color = vec4(color, 1.0);
}
