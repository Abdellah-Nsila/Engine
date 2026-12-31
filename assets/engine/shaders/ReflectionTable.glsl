// Calculates how strongly a surface reflects its surroundings. X is the angle to the camera
// and Y the roughness. The result is for a reflection color of 0 (red) and 1 (green).

#type vertex
#include "Fullscreen.glsl"

#type fragment
#include "Sampling.glsl"

layout(location = 0) in vec2 v_UV;
layout(location = 0) out vec2 o_Result;

void main()
{
	float NoV = v_UV.x;
	float alpha = v_UV.y * v_UV.y;
	vec3 view = vec3(sqrt(1.0 - NoV * NoV), 0.0, NoV);
	vec2 result = vec2(0.0);
	const uint count = 256u;
	for (uint i = 0u; i < count; i++)
	{
		vec3 halfway = SampleDistribution(GetSequence(i, count), alpha);
		vec3 direction = reflect(-view, halfway);
		float NoL = clamp(direction.z, 0.0, 1.0);
		float NoH = clamp(halfway.z, 0.0, 1.0);
		float VoH = clamp(dot(view, halfway), 0.0, 1.0);
		if (NoL <= 0.0)
			continue;
		float visible = GetVisibility(alpha, NoV, NoL) * NoL * VoH / NoH;
		float fresnel = pow(1.0 - VoH, 5.0);
		result += vec2(fresnel, 1.0) * visible;
	}
	o_Result = result * 4.0 / float(count);
}
