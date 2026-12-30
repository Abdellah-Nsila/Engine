// Draws the surroundings and the sun behind everything else.

#include "Frame.glsl"

layout(std140, binding = 1) uniform Settings
{
	vec4 u_Right;	// The direction to the right edge of the image
	vec4 u_Up;		// To the top edge
	vec4 u_Forward; // To the center
	vec4 u_SunDisc; // Brightness, then the cosine of its size
};

#type vertex
layout(location = 0) out vec3 v_Direction;

void main()
{
	vec2 position = vec2(gl_VertexID & 2, (gl_VertexID << 1) & 2) * 2.0 - 1.0;
	v_Direction = u_Forward.xyz + u_Right.xyz * position.x - u_Up.xyz * position.y;
	gl_Position = vec4(position.x, -position.y, 0.0, 1.0); // Infinitely far away
}

#type fragment
#include "Color.glsl"

layout(binding = 4) uniform samplerCube u_Background;

layout(location = 0) in vec3 v_Direction;
layout(location = 0) out vec4 o_Color;

void main()
{
	vec3 direction = normalize(v_Direction);
	vec4 background = textureLod(u_Background, direction, 0.0);
	vec3 color = background.rgb * u_Environment.x;
	float cosine = dot(direction, u_SunDirection.xyz);
	float edge = fwidth(cosine);
	color += u_SunDisc.rgb * smoothstep(u_SunDisc.a - edge, u_SunDisc.a + edge, cosine) * background.a;
	o_Color = vec4(HideSteps(color, gl_FragCoord.xy), 1.0);
}
