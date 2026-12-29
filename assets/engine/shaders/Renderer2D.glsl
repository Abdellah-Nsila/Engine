// Draws images, shapes and text of Renderer2D. Every instance is one rectangle.
// WRITE_SRGB is for targets that do not convert the colors on their own.

const uint KindImage = 0u;
const uint KindShape = 1u;
const uint KindText = 2u;

layout(std140, binding = 0) uniform Pass
{
	mat4 u_ViewProjection;
	vec2 u_TargetSize; // In pixels
};

#type vertex
layout(location = 0) in vec3 a_Center;
layout(location = 1) in vec3 a_AxisX; // From the center to the right edge
layout(location = 2) in vec3 a_AxisY; // From the center to the top edge
layout(location = 3) in vec4 a_UV;	  // Left, top, right, bottom
layout(location = 4) in vec4 a_Color;
layout(location = 5) in vec4 a_Parameters; // Different for every kind, see below
layout(location = 6) in uvec4 a_Options;   // Kind, texture slot, 1 if additive

layout(location = 0) out vec2 v_Position; // From the center, in units of the world
layout(location = 1) out vec2 v_UV;
layout(location = 2) flat out vec2 v_HalfSize;
layout(location = 3) flat out vec4 v_UVBounds;
layout(location = 4) flat out vec4 v_Color;
layout(location = 5) flat out vec4 v_Parameters;
layout(location = 6) flat out uvec3 v_Options;

void main()
{
	// A strip of two triangles: top left, bottom left, top right, bottom right.
	vec2 corner = vec2(gl_VertexID >> 1, 1 - (gl_VertexID & 1)) * 2.0 - 1.0;

	v_HalfSize = vec2(length(a_AxisX), length(a_AxisY));
	vec2 extent = corner;
	if (a_Options.x == KindShape)
	{
		// Smooth edges need one more pixel around the shape.
		vec4 center = u_ViewProjection * vec4(a_Center, 1.0);
		vec3 up = vec3(u_ViewProjection[0].y, u_ViewProjection[1].y, u_ViewProjection[2].y);
		float pixel = 2.0 * abs(center.w) / max(length(up) * u_TargetSize.y, 1.0e-6);
		extent += corner * pixel / max(v_HalfSize, vec2(1.0e-6));
	}
	gl_Position = u_ViewProjection * vec4(a_Center + a_AxisX * extent.x + a_AxisY * extent.y, 1.0);

	v_Position = extent * v_HalfSize;
	v_UV = mix(a_UV.xw, a_UV.zy, corner * 0.5 + 0.5);
	v_UVBounds = vec4(min(a_UV.xy, a_UV.zw), max(a_UV.xy, a_UV.zw));
	if (a_Options.x == KindImage)
		v_UVBounds += vec4(a_Parameters.xy, -a_Parameters.xy);
	v_Color = a_Color;
	v_Parameters = a_Parameters;
	v_Options = a_Options.xyz;
}

#type fragment
#include "Color.glsl"

layout(binding = 0) uniform sampler2D u_Images[16];

layout(location = 0) in vec2 v_Position;
layout(location = 1) in vec2 v_UV;
layout(location = 2) flat in vec2 v_HalfSize;
layout(location = 3) flat in vec4 v_UVBounds;
layout(location = 4) flat in vec4 v_Color;
layout(location = 5) flat in vec4 v_Parameters;
layout(location = 6) flat in uvec3 v_Options;

layout(location = 0) out vec4 o_Color;

vec4 SampleImage(uint slot, vec2 uv)
{
	// One draw call contains rectangles with different images. GPUs need a constant number
	// for the image, because they shade many pixels at once.
	switch (slot)
	{
		case 0u: return texture(u_Images[0], uv);
		case 1u: return texture(u_Images[1], uv);
		case 2u: return texture(u_Images[2], uv);
		case 3u: return texture(u_Images[3], uv);
		case 4u: return texture(u_Images[4], uv);
		case 5u: return texture(u_Images[5], uv);
		case 6u: return texture(u_Images[6], uv);
		case 7u: return texture(u_Images[7], uv);
		case 8u: return texture(u_Images[8], uv);
		case 9u: return texture(u_Images[9], uv);
		case 10u: return texture(u_Images[10], uv);
		case 11u: return texture(u_Images[11], uv);
		case 12u: return texture(u_Images[12], uv);
		case 13u: return texture(u_Images[13], uv);
		case 14u: return texture(u_Images[14], uv);
		default: return texture(u_Images[15], uv);
	}
}

// Negative inside of a rectangle with round corners.
float GetRectangleDistance(vec2 position, vec2 halfSize, float radius)
{
	vec2 outside = abs(position) - halfSize + radius;
	return length(max(outside, vec2(0.0))) + min(max(outside.x, outside.y), 0.0) - radius;
}

void main()
{
	vec4 color = v_Color;
	uint kind = v_Options.x;
	if (kind == KindImage)
	{
		// Parameters: the size of half an image pixel. The clamp keeps neighbours in a
		// sprite sheet out of the picture.
		color *= SampleImage(v_Options.y, clamp(v_UV, v_UVBounds.xy, v_UVBounds.zw));
	}
	else
	{
		// The size of one screen pixel in the world
		float pixel = max(length(dFdx(v_Position)), length(dFdy(v_Position)));
		if (kind == KindShape)
		{
			// Parameters: corner radius, and the width of the outline or zero
			float distance = GetRectangleDistance(v_Position, v_HalfSize, v_Parameters.x);
			if (v_Parameters.y > 0.0)
				distance = max(distance, -distance - v_Parameters.y);
			color.a *= clamp(0.5 - distance / pixel, 0.0, 1.0);
		}
		else
		{
			// Parameters: distance range of the font in the world, extra weight, softness
			float distance = (SampleImage(v_Options.y, v_UV).r - 0.5) * v_Parameters.x + v_Parameters.y;
			float blur = max(pixel, v_Parameters.z);
			color.a *= clamp(distance / blur + 0.5, 0.0, 1.0);
		}
	}

#ifdef WRITE_SRGB
	color.rgb = LinearToSrgb(color.rgb);
#endif
	// The color is already multiplied by alpha. Without alpha it only adds light.
	o_Color = vec4(color.rgb * color.a, v_Options.z == 1u ? 0.0 : color.a);
}
