// Light that comes from the surroundings, from all sides at once. See Environment.h.

layout(binding = 1) uniform samplerCube u_Reflections; // One mip level for each roughness
layout(binding = 2) uniform samplerCube u_DiffuseLight;
layout(binding = 3) uniform sampler2D u_ReflectionTable; // See ReflectionTable.glsl

void AddSurroundings(inout Reflection result, Surface surface, Shading shading)
{
	// How much of the surroundings the surface reflects. Metal colors it, all others do not.
	vec3 reflected = mix(shading.Table.xxx, shading.Table.yyy, shading.SpecularColor);

	vec3 diffuse = shading.DiffuseColor * texture(u_DiffuseLight, shading.Normal).rgb;
	diffuse *= (1.0 - reflected) * surface.Occlusion;

	// The reflection of a rough surface comes more from above than from the mirrored direction.
	vec3 mirrored = reflect(-shading.View, shading.Normal);
	vec3 direction = mix(mirrored, shading.Normal, shading.Alpha * shading.Alpha);
	vec3 specular = textureLod(u_Reflections, direction, sqrt(shading.Alpha) * u_Environment.y).rgb;
	specular *= reflected * shading.Compensation;
	// Corners that get no light from the surroundings also reflect little of them.
	float occlusion = pow(shading.NoV + surface.Occlusion, exp2(-16.0 * shading.Alpha - 1.0));
	specular *= clamp(occlusion - 1.0 + surface.Occlusion, 0.0, 1.0);
	// A bump can mirror a direction that lies below the surface.
	float horizon = min(1.0 + dot(mirrored, surface.GeometryNormal), 1.0);
	specular *= horizon * horizon;

	if (surface.Clearcoat > 0.0)
	{
		float fresnel = GetFresnel(0.04, shading.ClearcoatNoV) * surface.Clearcoat;
		diffuse *= 1.0 - fresnel;
		specular *= 1.0 - fresnel;
		vec3 coatDirection = reflect(-shading.View, surface.GeometryNormal);
		specular += textureLod(u_Reflections, coatDirection, sqrt(shading.ClearcoatAlpha) * u_Environment.y).rgb *
					fresnel * surface.Occlusion;
	}
	result.Diffuse += diffuse * u_Environment.x;
	result.Specular += specular * u_Environment.x;
}
