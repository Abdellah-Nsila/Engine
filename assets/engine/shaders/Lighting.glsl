// How a surface reflects light. The formulas are explained in the Filament documentation:
// https://google.github.io/filament/Filament.md.html

const float Pi = 3.14159265359;

// What the material says about one point.
struct Surface
{
	vec3 BaseColor;
	float Alpha;
	vec3 Normal;		 // With the bumps of the normal map
	vec3 GeometryNormal; // Without them
	float Metallic;
	float Roughness;
	float Occlusion; // 0 in deep corners that light from the sky does not reach, else 1
	vec3 Emissive;
	float Clearcoat;
	float ClearcoatRoughness;
};

// Light that leaves the surface towards the camera. Transparent surfaces need both parts,
// because reflections stay visible even on clear glass.
struct Reflection
{
	vec3 Diffuse;
	vec3 Specular;
};

// Values that all lights share.
struct Shading
{
	vec3 Normal;
	vec3 View; // To the camera
	float NoV;
	vec3 DiffuseColor;
	vec3 SpecularColor; // The reflection when looking straight at the surface
	float Alpha;		// The square of the roughness
	float ClearcoatAlpha;
	float ClearcoatNoV;
	vec2 Table;		   // See ReflectionTable.glsl
	vec3 Compensation; // Light that goes back and forth between the bumps of a rough metal
};

Shading GetShading(Surface surface, vec3 view, sampler2D reflectionTable)
{
	Shading shading;
	shading.Normal = surface.Normal;
	shading.View = view;
	shading.NoV = max(abs(dot(surface.Normal, view)), 1.0e-4);
	shading.DiffuseColor = surface.BaseColor * (1.0 - surface.Metallic);
	// Everything that is not metal reflects about 4 percent.
	shading.SpecularColor = mix(vec3(0.04), surface.BaseColor, surface.Metallic);

	// Small bumps would make single pixels flash. Where the normal changes a lot from pixel to
	// pixel, the surface looks rougher instead.
	vec3 changeX = dFdx(surface.Normal);
	vec3 changeY = dFdy(surface.Normal);
	float variance = 0.25 * (dot(changeX, changeX) + dot(changeY, changeY));
	float roughness = max(surface.Roughness, 0.045);
	float alpha = roughness * roughness;
	shading.Alpha = sqrt(clamp(alpha * alpha + min(2.0 * variance, 0.18), 0.0, 1.0));

	float clearcoatRoughness = max(surface.ClearcoatRoughness, 0.045);
	shading.ClearcoatAlpha = clearcoatRoughness * clearcoatRoughness;
	shading.ClearcoatNoV = max(abs(dot(surface.GeometryNormal, view)), 1.0e-4);

	shading.Table = textureLod(reflectionTable, vec2(shading.NoV, sqrt(shading.Alpha)), 0.0).rg;
	shading.Compensation = 1.0 + shading.SpecularColor * (1.0 / max(shading.Table.y, 0.05) - 1.0);
	return shading;
}

// How many of the tiny mirrors that make up the surface point in the right direction (GGX).
float GetDistribution(float alpha, float NoH)
{
	float a = NoH * alpha;
	float k = alpha / (1.0 - NoH * NoH + a * a);
	return k * k / Pi;
}

// How many of them are not hidden by others (Smith). Contains the division by 4 * NoL * NoV.
float GetVisibility(float alpha, float NoV, float NoL)
{
	float a2 = alpha * alpha;
	float light = NoV * sqrt(NoL * NoL * (1.0 - a2) + a2);
	float view = NoL * sqrt(NoV * NoV * (1.0 - a2) + a2);
	return 0.5 / max(light + view, 1.0e-5);
}

// Every surface reflects more at a flat angle (Schlick).
vec3 GetFresnel(vec3 color, float VoH)
{
	float strength = pow(1.0 - VoH, 5.0);
	return color + (clamp(dot(color, vec3(16.5)), 0.0, 1.0) - color) * strength;
}

float GetFresnel(float value, float VoH)
{
	return value + (1.0 - value) * pow(1.0 - VoH, 5.0);
}

// Adds a light that comes from one direction.
void AddLight(inout Reflection result, Surface surface, Shading shading, vec3 direction, vec3 color)
{
	float NoL = dot(shading.Normal, direction);
	if (NoL <= 0.0)
		return;
	vec3 halfway = normalize(shading.View + direction);
	float NoH = clamp(dot(shading.Normal, halfway), 0.0, 1.0);
	float VoH = clamp(dot(shading.View, halfway), 0.0, 1.0);

	vec3 specular = GetDistribution(shading.Alpha, NoH) * GetVisibility(shading.Alpha, shading.NoV, NoL) *
					GetFresnel(shading.SpecularColor, VoH) * shading.Compensation;
	vec3 light = color * NoL;
	float throughCoat = 1.0;
	if (surface.Clearcoat > 0.0)
	{
		float coatNoL = clamp(dot(surface.GeometryNormal, direction), 0.0, 1.0);
		float coatNoH = clamp(dot(surface.GeometryNormal, halfway), 0.0, 1.0);
		float fresnel = GetFresnel(0.04, VoH) * surface.Clearcoat;
		float coat = GetDistribution(shading.ClearcoatAlpha, coatNoH) *
					 GetVisibility(shading.ClearcoatAlpha, shading.ClearcoatNoV, max(coatNoL, 1.0e-4)) * fresnel;
		result.Specular += coat * color * coatNoL;
		throughCoat = 1.0 - fresnel; // The paint below gets the rest.
	}
	result.Diffuse += shading.DiffuseColor / Pi * light * throughCoat;
	result.Specular += specular * light * throughCoat;
}
