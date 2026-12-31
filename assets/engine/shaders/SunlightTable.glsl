// Calculates how much sunlight arrives at a height above the ground. See Atmosphere.glsl.

layout(std140, binding = 0) uniform Settings
{
	float u_Haze;
};

#type vertex
#include "Fullscreen.glsl"

#type fragment
#include "Atmosphere.glsl"

layout(location = 0) in vec2 v_UV;
layout(location = 0) out vec4 o_Light;

void main()
{
	// The reverse of GetTablePlace
	float cosine = v_UV.x * v_UV.x * 1.25 - 0.25;
	float radius = GroundRadius + v_UV.y * v_UV.y * (SpaceRadius - GroundRadius);
	vec3 start = vec3(0.0, radius, 0.0);
	vec3 direction = vec3(sqrt(1.0 - cosine * cosine), cosine, 0.0);

	const int steps = 40;
	float stepLength = GetExitDistance(start, direction, SpaceRadius) / float(steps);
	vec3 depth = vec3(0.0);
	for (int i = 0; i < steps; i++)
	{
		vec3 point = start + direction * (float(i) + 0.5) * stepLength;
		depth += GetExtinction(GetDensity(max(length(point) - GroundRadius, 0.0))) * stepLength;
	}

	// The planet hides a sun below the horizon. From high above, the horizon is lower.
	float horizon = -sqrt(1.0 - (GroundRadius / radius) * (GroundRadius / radius));
	float visible = smoothstep(horizon - 0.01, horizon + 0.01, cosine);
	o_Light = vec4(exp(-depth) * visible, 1.0);
}
