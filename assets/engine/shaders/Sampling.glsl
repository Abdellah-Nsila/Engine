// Directions for adding up light by looking at a number of examples.

#include "Lighting.glsl"

// Points that fill a square evenly (Hammersley).
vec2 GetSequence(uint index, uint count)
{
	return vec2((float(index) + 0.5) / float(count), float(bitfieldReverse(index)) * 2.3283064365386963e-10);
}

// A coordinate system whose Z axis is the normal.
mat3 GetBase(vec3 normal)
{
	vec3 up = abs(normal.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
	vec3 right = normalize(cross(up, normal));
	return mat3(right, cross(normal, right), normal);
}

// More directions close to the normal, because they bring more light to a surface.
vec3 SampleCosine(vec2 point)
{
	float angle = 2.0 * Pi * point.x;
	float radius = sqrt(point.y);
	return vec3(radius * cos(angle), radius * sin(angle), sqrt(1.0 - point.y));
}

// Directions of the tiny mirrors of a rough surface (GGX).
vec3 SampleDistribution(vec2 point, float alpha)
{
	float angle = 2.0 * Pi * point.x;
	float cosine = sqrt((1.0 - point.y) / (1.0 + (alpha * alpha - 1.0) * point.y));
	float sine = sqrt(1.0 - cosine * cosine);
	return vec3(sine * cos(angle), sine * sin(angle), cosine);
}
