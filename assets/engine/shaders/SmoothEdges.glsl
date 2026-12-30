// Smooths the stairs along the edges of a finished image. This is the idea of FXAA by Timothy
// Lottes: find an edge, walk along it to both ends, and mix with the pixel on the other side,
// depending on where on the step this pixel is. The original compares brightness. This one
// compares colors, because a beige wall can be as bright as the blue sky behind it.
//
// The image holds sRGB values.

layout(std140, binding = 0) uniform Settings
{
	vec2 u_PixelSize;
};

#type vertex
#include "Fullscreen.glsl"

#type fragment
#include "Color.glsl"

layout(binding = 0) uniform sampler2D u_Image;

layout(location = 0) in vec2 v_UV;
layout(location = 0) out vec4 o_Color;

const float SmallestContrast = 0.04;
const float RelativeContrast = 0.125; // Compared with the brightness of the pixel
const float SinglePixels = 0.6;		  // How much single pixels and thin lines are blurred
// The distance of every step along the edge, in pixels. Later steps are less exact.
const float Steps[8] = float[](1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 4.0, 8.0);

// Finds the neighbour that is most different.
void KeepLargest(inout vec3 largest, vec3 difference)
{
	if (dot(difference, difference) > dot(largest, largest))
		largest = difference;
}

vec3 GetResult()
{
	vec3 center = textureLod(u_Image, v_UV, 0.0).rgb;
	vec3 north = textureLodOffset(u_Image, v_UV, 0.0, ivec2(0, -1)).rgb - center;
	vec3 south = textureLodOffset(u_Image, v_UV, 0.0, ivec2(0, 1)).rgb - center;
	vec3 west = textureLodOffset(u_Image, v_UV, 0.0, ivec2(-1, 0)).rgb - center;
	vec3 east = textureLodOffset(u_Image, v_UV, 0.0, ivec2(1, 0)).rgb - center;
	vec3 largest = north;
	KeepLargest(largest, south);
	KeepLargest(largest, west);
	KeepLargest(largest, east);
	// For gray pixels, this is the difference of their brightness.
	float contrast = length(largest) * 0.577;
	float brightness = max(center.r, max(center.g, center.b));
	if (contrast < max(SmallestContrast, brightness * RelativeContrast))
		return center;

	// From here on, one number per pixel is enough: 0 is this pixel and 1 the most different one.
	vec3 scale = largest / dot(largest, largest);
	float n = dot(north, scale);
	float s = dot(south, scale);
	float w = dot(west, scale);
	float e = dot(east, scale);
	float nw = dot(textureLodOffset(u_Image, v_UV, 0.0, ivec2(-1, -1)).rgb - center, scale);
	float ne = dot(textureLodOffset(u_Image, v_UV, 0.0, ivec2(1, -1)).rgb - center, scale);
	float sw = dot(textureLodOffset(u_Image, v_UV, 0.0, ivec2(-1, 1)).rgb - center, scale);
	float se = dot(textureLodOffset(u_Image, v_UV, 0.0, ivec2(1, 1)).rgb - center, scale);

	// A pixel that is different from everything around it
	float average = (2.0 * (n + s + w + e) + nw + ne + sw + se) / 12.0;
	float single = smoothstep(0.0, 1.0, clamp(abs(average), 0.0, 1.0));
	single *= single * SinglePixels;

	float changeY = 2.0 * abs(n + s) + abs(nw + sw - 2.0 * w) + abs(ne + se - 2.0 * e);
	float changeX = 2.0 * abs(w + e) + abs(nw + ne - 2.0 * n) + abs(sw + se - 2.0 * s);
	bool isHorizontal = changeY >= changeX;

	// The edge lies between this pixel and one of its neighbours.
	float before = isHorizontal ? n : w;
	float after = isHorizontal ? s : e;
	bool isBefore = abs(before) >= abs(after);
	float other = isBefore ? before : after;
	vec2 across = isHorizontal ? vec2(0.0, u_PixelSize.y) : vec2(u_PixelSize.x, 0.0);
	if (isBefore)
		across = -across;
	vec2 along = isHorizontal ? vec2(u_PixelSize.x, 0.0) : vec2(0.0, u_PixelSize.y);

	// Between the two pixels, the image has their average. Where this changes a lot, the edge
	// ends.
	float edge = other * 0.5;
	float limit = abs(other) * 0.25;
	vec2 start = v_UV + across * 0.5;
	float distanceA = 0.0;
	float distanceB = 0.0;
	float differenceA = 0.0;
	float differenceB = 0.0;
	bool isDoneA = false;
	bool isDoneB = false;
	for (int i = 0; i < Steps.length() && !(isDoneA && isDoneB); i++)
	{
		if (!isDoneA)
		{
			distanceA += Steps[i];
			differenceA = dot(textureLod(u_Image, start - along * distanceA, 0.0).rgb - center, scale) - edge;
			isDoneA = abs(differenceA) >= limit;
		}
		if (!isDoneB)
		{
			distanceB += Steps[i];
			differenceB = dot(textureLod(u_Image, start + along * distanceB, 0.0).rgb - center, scale) - edge;
			isDoneB = abs(differenceB) >= limit;
		}
	}

	// Only the pixels on one side of the step move, or the edge would get thicker.
	bool isNearA = distanceA < distanceB;
	float nearest = min(distanceA, distanceB);
	bool isRightSide = ((isNearA ? differenceA : differenceB) < 0.0) != (edge > 0.0);
	float shift = isRightSide ? 0.5 - nearest / (distanceA + distanceB) : 0.0;
	return textureLod(u_Image, v_UV + across * max(shift, single), 0.0).rgb;
}

void main()
{
	vec3 color = GetResult();
#ifndef WRITE_SRGB
	color = SrgbToLinear(color);
#endif
	o_Color = vec4(color, 1.0);
}
