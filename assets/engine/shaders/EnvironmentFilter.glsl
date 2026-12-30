// Prepares the light of the surroundings, so that shaders need only one look at a texture:
// blurred reflections for a roughness, or, with DIFFUSE, the light that arrives from the whole
// half of the world in front of a surface.

layout(std140, binding = 0) uniform Settings
{
	uint u_Face;
	float u_Roughness;
	float u_SourceSize; // Pixels along one side of the largest source image
};

#type vertex
#include "CubeFace.glsl"

#type fragment
#include "Sampling.glsl"

layout(binding = 0) uniform samplerCube u_Source;

layout(location = 0) in vec3 v_Direction;
layout(location = 0) out vec4 o_Color;

// Few directions are enough when each one reads an image that is already blurred. The size
// of the area that a direction stands for decides which one.
float GetLevel(float probability, float count)
{
	float areaPerSample = 1.0 / (count * probability + 1.0e-6);
	float areaPerPixel = 4.0 * Pi / (6.0 * u_SourceSize * u_SourceSize);
	return max(0.5 * log2(areaPerSample / areaPerPixel) + 1.0, 0.0);
}

void main()
{
	vec3 normal = normalize(v_Direction);
	mat3 base = GetBase(normal);
	vec3 sum = vec3(0.0);

#ifdef DIFFUSE
	const uint count = 256u;
	for (uint i = 0u; i < count; i++)
	{
		vec3 local = SampleCosine(GetSequence(i, count));
		sum += textureLod(u_Source, base * local, GetLevel(local.z / Pi, float(count))).rgb;
	}
	o_Color = vec4(sum / float(count), 1.0);
#else
	if (u_Roughness == 0.0)
	{
		o_Color = vec4(textureLod(u_Source, normal, 0.0).rgb, 1.0);
		return;
	}
	const uint count = 96u;
	float alpha = u_Roughness * u_Roughness;
	float weight = 0.0;
	for (uint i = 0u; i < count; i++)
	{
		// The surface is seen from straight above. This is not exact, but needs no angle.
		vec3 halfway = SampleDistribution(GetSequence(i, count), alpha);
		vec3 direction = 2.0 * halfway.z * halfway - vec3(0.0, 0.0, 1.0);
		if (direction.z <= 0.0)
			continue;
		float probability = GetDistribution(alpha, halfway.z) * 0.25;
		sum += textureLod(u_Source, base * direction, GetLevel(probability, float(count))).rgb * direction.z;
		weight += direction.z;
	}
	o_Color = vec4(sum / weight, 1.0);
#endif
}
