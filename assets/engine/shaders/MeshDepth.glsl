// Draws only the depth of a mesh, for shadows.

#include "Frame.glsl"
#define DEPTH_ONLY

#type vertex
#include "MeshVertex.glsl"

#type fragment
#ifdef ALPHA_MASK
#include "Material.glsl"

layout(location = 3) in vec2 v_UV;
layout(location = 4) in vec4 v_Color;

void main()
{
	float alpha = u_BaseColor.a * v_Color.a;
	if (HasFeature(FeatureBaseColorImage))
		alpha *= texture(u_BaseColorImage, v_UV * u_UVTransform.xy + u_UVTransform.zw).a;
	if (alpha < u_Emissive.a)
		discard;
}
#else
void main() {}
#endif
