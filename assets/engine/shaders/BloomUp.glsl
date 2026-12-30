// Doubles a small blurred image and mixes it with the next larger one.

layout(std140, binding = 0) uniform Settings
{
	vec2 u_PixelSize; // 1 / size of the source
	float u_Part;	  // How much the smaller image counts
};

#type vertex
#include "Fullscreen.glsl"

#type fragment
layout(binding = 0) uniform sampler2D u_Source;

layout(location = 0) in vec2 v_UV;
layout(location = 0) out vec4 o_Color;

vec3 Read(float x, float y)
{
	return textureLod(u_Source, v_UV + vec2(x, y) * u_PixelSize, 0.0).rgb;
}

void main()
{
	vec3 color = Read(0.0, 0.0) * 4.0;
	color += (Read(-1.0, 0.0) + Read(1.0, 0.0) + Read(0.0, -1.0) + Read(0.0, 1.0)) * 2.0;
	color += Read(-1.0, -1.0) + Read(1.0, -1.0) + Read(-1.0, 1.0) + Read(1.0, 1.0);
	o_Color = vec4(color / 16.0, u_Part);
}
