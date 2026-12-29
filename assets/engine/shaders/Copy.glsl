// Copies an image to the window. FROM_LINEAR converts linear colors to sRGB.

#type vertex
#include "Fullscreen.glsl"

#type fragment
#include "Color.glsl"

layout(binding = 0) uniform sampler2D u_Image;

layout(location = 0) in vec2 v_UV;
layout(location = 0) out vec4 o_Color;

void main()
{
	o_Color = vec4(texture(u_Image, v_UV).rgb, 1.0);
#ifdef FROM_LINEAR
	o_Color.rgb = LinearToSrgb(o_Color.rgb);
#endif
}
