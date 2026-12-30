// The fragment stage for everything that Renderer3D draws.

#include "Color.glsl"
#include "Lighting.glsl"
#include "EnvironmentLight.glsl"
#include "Lights.glsl"
#include "Material.glsl"
#include "SunShadow.glsl"

layout(location = 0) in vec3 v_Position;
layout(location = 1) in vec3 v_Normal;
layout(location = 2) in vec4 v_Tangent;
layout(location = 3) in vec2 v_UV;
layout(location = 4) in vec4 v_Color;
layout(location = 5) flat in float v_Side;

layout(location = 0) out vec4 o_Color;

Surface GetSurface()
{
	Surface surface;
	vec2 uv = v_UV * u_UVTransform.xy + u_UVTransform.zw;
	vec4 baseColor = u_BaseColor * v_Color;
	if (HasFeature(FeatureBaseColorImage))
		baseColor *= texture(u_BaseColorImage, uv);
	surface.BaseColor = baseColor.rgb;
	surface.Alpha = baseColor.a;

	surface.Metallic = u_SurfaceValues.x;
	surface.Roughness = u_SurfaceValues.y;
	surface.Occlusion = 1.0;
	if (HasFeature(FeatureSurfaceImage))
	{
		vec3 values = texture(u_SurfaceImage, uv).rgb;
		surface.Occlusion = 1.0 + u_SurfaceValues.z * (values.r - 1.0);
		surface.Roughness *= values.g;
		surface.Metallic *= values.b;
	}

	// The back of a double-sided surface looks to the other side, and its bumps are dents.
	// Mirroring swaps front and back.
	float side = gl_FrontFacing ? v_Side : -v_Side;
	vec3 normal = normalize(v_Normal + vec3(0.0, 1.0e-6, 0.0));
	surface.GeometryNormal = normal * side;
	if (HasFeature(FeatureNormalImage))
	{
		// Only X and Y come from the image, because compressed images have no space for Z.
		vec3 bump;
		bump.xy = texture(u_NormalImage, uv).xy * 2.0 - 1.0;
		bump.z = sqrt(max(1.0 - dot(bump.xy, bump.xy), 0.0));
		bump.xy *= u_SurfaceValues.w;
		vec3 tangent = normalize(v_Tangent.xyz - normal * dot(normal, v_Tangent.xyz));
		vec3 bitangent = cross(normal, tangent) * v_Tangent.w;
		normal = normalize(tangent * bump.x + bitangent * bump.y + normal * bump.z);
	}
	surface.Normal = normal * side;

	surface.Emissive = u_Emissive.rgb;
	if (HasFeature(FeatureEmissiveImage))
		surface.Emissive *= texture(u_EmissiveImage, uv).rgb;
	surface.Clearcoat = u_Clearcoat.x;
	surface.ClearcoatRoughness = u_Clearcoat.y;
	return surface;
}

void main()
{
	Surface surface = GetSurface();
#ifdef ALPHA_MASK
	if (surface.Alpha < u_Emissive.a)
		discard;
#endif
	if (!HasFeature(FeatureBlend))
		surface.Alpha = 1.0;

	Reflection reflection = Reflection(vec3(0.0), vec3(0.0));
	if (HasFeature(FeatureUnlit))
		reflection.Diffuse = surface.BaseColor;
	else
	{
		Shading shading = GetShading(surface, normalize(-v_Position), u_ReflectionTable);
		// Only surfaces that face the sun can be in its light.
		if (dot(surface.GeometryNormal, u_SunDirection.xyz) > 0.0)
		{
			float light = GetSunLight(v_Position, surface.GeometryNormal);
			AddLight(reflection, surface, shading, u_SunDirection.xyz, u_SunColor.rgb * light);
		}
		AddLights(reflection, surface, shading, v_Position);
		AddSurroundings(reflection, surface, shading);
	}

	// The target blends with a color that is already multiplied by alpha.
	o_Color = vec4(reflection.Diffuse * surface.Alpha + reflection.Specular + surface.Emissive, surface.Alpha);
}
