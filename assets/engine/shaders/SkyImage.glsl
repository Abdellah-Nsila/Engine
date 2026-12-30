// Draws the surroundings of a scene into a cubemap: a sky that is calculated from the position
// of the sun, or, with FROM_IMAGE, a photo of real surroundings. Alpha says how much of the
// sun is visible in that direction.
//
// Air scatters blue light more than red light. The shader walks along the view through the
// atmosphere and adds up the sunlight that is scattered towards the camera.

layout(std140, binding = 0) uniform Settings
{
	vec4 u_SunDirection; // To the sun
	vec4 u_GroundColor;
	float u_Haze;
	float u_Clouds;
	float u_Angle; // Turns the image
	uint u_Face;
};

#type vertex
#include "CubeFace.glsl"

#type fragment
#include "Color.glsl"

layout(location = 0) in vec3 v_Direction;
layout(location = 0) out vec4 o_Color;

const float Pi = 3.14159265359;

#ifdef FROM_IMAGE

layout(binding = 0) uniform sampler2D u_Image;

void main()
{
	vec3 direction = normalize(v_Direction);
	float angle = atan(direction.x, -direction.z) + u_Angle;
	vec2 uv = vec2(angle / (2.0 * Pi) + 0.5, acos(clamp(direction.y, -1.0, 1.0)) / Pi);
	// A large photo has many pixels for each one of the cube, so read a smaller version of it.
	// The angles come from the direction, because uv jumps where the photo begins again.
	float angleOfPixel = max(length(dFdx(direction)), length(dFdy(direction)));
	float level = log2(angleOfPixel * float(textureSize(u_Image, 0).x) / (2.0 * Pi));
	// The photo has its own sun.
	o_Color = vec4(textureLod(u_Image, uv, level).rgb, 0.0);
}

#else

#include "Atmosphere.glsl"

layout(binding = 0) uniform sampler2D u_SunlightTable;

// The part of the sunlight that arrives at a point
vec3 GetSunlight(vec3 position)
{
	float radius = length(position);
	return textureLod(u_SunlightTable,
					  GetTablePlace(radius - GroundRadius, dot(position, u_SunDirection.xyz) / radius), 0.0).rgb;
}

vec3 GetSky(vec3 direction)
{
	vec3 start = vec3(0.0, GroundRadius + 200.0, 0.0);
	float pathLength = GetExitDistance(start, direction, SpaceRadius);

	float cosine = dot(direction, u_SunDirection.xyz);
	float airPhase = 3.0 / (16.0 * Pi) * (1.0 + cosine * cosine);
	const float g = 0.76; // Haze scatters mostly forward, which gives the glow around the sun.
	float hazePhase = 3.0 / (8.0 * Pi) * (1.0 - g * g) * (1.0 + cosine * cosine) /
					  ((2.0 + g * g) * pow(1.0 + g * g - 2.0 * g * cosine, 1.5));
	// Light that was scattered more than once comes from all sides.
	const float manyPhase = 0.05;

	const int steps = 32;
	vec3 light = vec3(0.0);
	vec3 transmittance = vec3(1.0);
	float last = 0.0;
	for (int i = 0; i < steps; i++)
	{
		// Shorter steps close to the ground, where the air is dense
		float next = pathLength * pow(float(i + 1) / float(steps), 2.0);
		float stepLength = next - last;
		vec3 point = start + direction * (last + stepLength * 0.5);
		last = next;

		vec3 density = GetDensity(max(length(point) - GroundRadius, 0.0));
		vec3 air = AirScattering * density.x;
		float haze = HazeScattering * density.y;
		vec3 scattered = GetSunlight(point) * (air * (airPhase + manyPhase) + haze * (hazePhase + manyPhase));
		light += transmittance * scattered * stepLength;
		transmittance *= exp(-GetExtinction(density) * stepLength);
	}
	return light;
}

// Whole numbers, because sin() differs between graphics cards, and so would the clouds.
uvec4 GetRandom(uvec4 x, uvec4 y)
{
	uvec4 value = x * 0x9E3779B1u ^ y * 0x85EBCA77u;
	value = (value ^ (value >> 15)) * 0x2C1B3C6Du;
	value = (value ^ (value >> 12)) * 0x297A2D39u;
	return value ^ (value >> 15);
}

float GetNoise(vec2 position)
{
	vec2 cell = floor(position);
	vec2 inside = position - cell;
	inside = inside * inside * (3.0 - 2.0 * inside);
	ivec4 corners = ivec4(cell, cell + 1.0);
	uvec4 random = GetRandom(uvec4(corners.xzxz), uvec4(corners.yyww));
	vec4 heights = vec4(random >> 8) / 16777215.0;
	return mix(mix(heights.x, heights.y, inside.x), mix(heights.z, heights.w, inside.x), inside.y);
}

float GetCloudDensity(vec2 position)
{
	const mat2 turn = mat2(1.6, 1.2, -1.2, 1.6);
	float sum = 0.0;
	float strength = 0.5;
	for (int i = 0; i < 6; i++)
	{
		sum += GetNoise(position) * strength;
		position = turn * position;
		strength *= 0.5;
	}
	return smoothstep(1.0 - u_Clouds * 0.75, 1.25 - u_Clouds * 0.5, sum + 0.25);
}

void main()
{
	vec3 direction = normalize(v_Direction);
	vec3 sun = u_SunDirection.xyz;
	// A white surface on the ground that faces the sun has a brightness of 1. The calculation
	// needs the light in space, before the air took a part of it.
	vec2 noon = GetTablePlace(200.0, max(sun.y, 0.15));
	float inSpace = Pi / Luminance(textureLod(u_SunlightTable, noon, 0.0).rgb);

	// A little above the horizon, so no direction goes through the ground
	vec3 color = GetSky(normalize(vec3(direction.x, max(direction.y, 0.002), direction.z))) * inSpace;
	float visibleSun = 1.0;

	if (u_Clouds > 0.0 && direction.y > 0.0)
	{
		vec2 position = direction.xz / (direction.y + 0.12) * 1.3;
		float density = GetCloudDensity(position);
		// Compare with the density in the direction of the sun to get a bright and a dark side.
		float towardsSun = GetCloudDensity(position + sun.xz * 0.12);
		float shade = clamp(1.0 - (towardsSun - density * 0.4) * 0.9, 0.25, 1.0);
		vec3 cloud = vec3(0.35 + 0.55 * shade) * smoothstep(-0.05, 0.2, sun.y);
		density *= smoothstep(0.02, 0.25, direction.y) * 0.9;
		color = mix(color, cloud, density);
		visibleSun -= density;
	}

	if (direction.y < 0.0)
	{
		vec3 sunlight = GetSunlight(vec3(0.0, GroundRadius + 200.0, 0.0)) * inSpace / Pi;
		vec3 ground = u_GroundColor.rgb * (sunlight * max(sun.y, 0.0) + 0.12 * smoothstep(-0.1, 0.2, sun.y));
		float part = smoothstep(0.0, 0.04, -direction.y);
		color = mix(color, ground, part);
		visibleSun = max(1.0 - part * 4.0, 0.0);
	}
	o_Color = vec4(color, visibleSun);
}

#endif
