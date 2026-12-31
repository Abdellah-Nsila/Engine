// Lines from DebugLines.h.

#include "Frame.glsl"

layout(std140, binding = 1) uniform Settings
{
	float u_Alpha;
	float u_Brightness;
};

#type vertex
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;

layout(location = 0) out vec3 v_Color;

void main()
{
	gl_Position = u_ViewProjection * vec4(a_Position - u_CameraPosition.xyz, 1.0);
	// A little closer to the camera, so lines on a surface do not disappear in it.
	gl_Position.z *= 1.002;
	v_Color = a_Color.rgb;
}

#type fragment
#include "Color.glsl"

layout(location = 0) in vec3 v_Color;
layout(location = 0) out vec4 o_Color;

void main()
{
	o_Color = vec4(SrgbToLinear(v_Color) * u_Brightness * u_Alpha, u_Alpha);
}
