// The settings and images of a material. See Engine/Renderer/Material.h.

layout(std140, binding = 1) uniform MaterialSettings
{
	vec4 u_BaseColor;
	vec4 u_Emissive;	  // Color, then the alpha below which a pixel is cut out
	vec4 u_UVTransform;	  // Scale, then offset
	vec4 u_SurfaceValues; // Metallic, roughness, strength of the occlusion, strength of the bumps
	vec4 u_Clearcoat;	  // Strength, roughness
	uint u_Features;
};

const uint FeatureBaseColorImage = 1u;
const uint FeatureSurfaceImage = 2u;
const uint FeatureNormalImage = 4u;
const uint FeatureEmissiveImage = 8u;
const uint FeatureUnlit = 16u;
const uint FeatureBlend = 32u; // Alpha makes the surface transparent

layout(binding = 8) uniform sampler2D u_BaseColorImage;
layout(binding = 9) uniform sampler2D u_SurfaceImage; // Occlusion, roughness, metallic
layout(binding = 10) uniform sampler2D u_NormalImage;
layout(binding = 11) uniform sampler2D u_EmissiveImage;

bool HasFeature(uint feature)
{
	return (u_Features & feature) != 0u;
}
