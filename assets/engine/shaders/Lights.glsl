// Lamps and spotlights. See LightGrid.h.

struct Light
{
	vec4 PositionAndRange; // Relative to the camera
	vec4 Color;			   // Then the scale of the cone
	vec4 Direction;		   // Then the offset of the cone
};

layout(std430, binding = 1) readonly buffer Lights { Light b_Lights[]; };
layout(std430, binding = 2) readonly buffer LightCells { uvec2 b_LightCells[]; }; // First number, count
layout(std430, binding = 3) readonly buffer LightNumbers { uint b_LightNumbers[]; };

void AddLights(inout Reflection reflection, Surface surface, Shading shading, vec3 position)
{
	if (u_LightGrid.w == 0.0)
		return;
	const uint columns = 16u;
	const uint rows = 9u;
	const float slices = 24.0;
	float distanceToCamera = 1.0 / gl_FragCoord.w;
	float slice = clamp(log2(distanceToCamera) * u_LightGrid.z + 1.0, 0.0, slices - 1.0);
	uvec3 place = uvec3(gl_FragCoord.xy * u_LightGrid.xy, slice);
	uvec2 cell = b_LightCells[(place.z * rows + place.y) * columns + place.x];

	for (uint i = 0u; i < cell.y; i++)
	{
		Light light = b_Lights[b_LightNumbers[cell.x + i]];
		vec3 toLight = light.PositionAndRange.xyz - position;
		float distanceSquared = dot(toLight, toLight);
		float part = distanceSquared / (light.PositionAndRange.w * light.PositionAndRange.w);
		if (part >= 1.0)
			continue;

		vec3 direction = toLight / sqrt(max(distanceSquared, 1.0e-8));
		// Light gets weaker with the square of the distance. The window makes it end softly.
		float window = 1.0 - part * part;
		float strength = window * window / max(distanceSquared, 1.0e-4);
		float cone = clamp(dot(-direction, light.Direction.xyz) * light.Color.w + light.Direction.w, 0.0, 1.0);
		strength *= cone * cone;
		if (strength > 0.0)
			AddLight(reflection, surface, shading, direction, light.Color.rgb * strength);
	}
}
