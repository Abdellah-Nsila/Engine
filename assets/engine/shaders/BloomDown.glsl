// Halves an image for the glow around bright things. Thirteen pixels in a wide pattern avoid
// flicker when a small bright thing moves (Jorge Jimenez, "Next Generation Post Processing in
// Call of Duty: Advanced Warfare").

layout(std140, binding = 0) uniform Settings
{
	vec2 u_PixelSize; // 1 / size of the source
};

#type vertex
#include "Fullscreen.glsl"

#type fragment
#include "Color.glsl"

layout(binding = 0) uniform sampler2D u_Source;

layout(location = 0) in vec2 v_UV;
layout(location = 0) out vec4 o_Color;

vec3 Read(float x, float y)
{
	vec3 color = textureLod(u_Source, v_UV + vec2(x, y) * u_PixelSize, 0.0).rgb;
#ifdef FIRST_STEP
	// One pixel without a valid color would turn into a large black square.
	if (any(isnan(color)) || any(isinf(color)))
		return vec3(0.0);
#endif
	return color;
}

// Four pixels as one. In the first step very bright single pixels count less, or they would
// turn into large flickering spots.
vec4 Average(vec3 a, vec3 b, vec3 c, vec3 d, float weight)
{
	vec3 color = (a + b + c + d) * 0.25;
#ifdef FIRST_STEP
	weight /= 1.0 + Luminance(color);
#endif
	return vec4(color, 1.0) * weight;
}

void main()
{
	vec3 topLeft = Read(-2.0, -2.0);
	vec3 top = Read(0.0, -2.0);
	vec3 topRight = Read(2.0, -2.0);
	vec3 left = Read(-2.0, 0.0);
	vec3 center = Read(0.0, 0.0);
	vec3 right = Read(2.0, 0.0);
	vec3 bottomLeft = Read(-2.0, 2.0);
	vec3 bottom = Read(0.0, 2.0);
	vec3 bottomRight = Read(2.0, 2.0);

	vec4 sum = Average(Read(-1.0, -1.0), Read(1.0, -1.0), Read(-1.0, 1.0), Read(1.0, 1.0), 0.5);
	sum += Average(topLeft, top, left, center, 0.125);
	sum += Average(top, topRight, center, right, 0.125);
	sum += Average(left, center, bottomLeft, bottom, 0.125);
	sum += Average(center, right, bottom, bottomRight, 0.125);
	o_Color = vec4(sum.rgb / sum.a, 1.0);
}
