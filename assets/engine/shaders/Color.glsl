// Monitors expect sRGB values. Light must be calculated with linear values.

vec3 LinearToSrgb(vec3 color)
{
	vec3 dark = color * 12.92;
	vec3 bright = 1.055 * pow(max(color, vec3(0.0)), vec3(1.0 / 2.4)) - 0.055;
	return mix(bright, dark, lessThanEqual(color, vec3(0.0031308)));
}

vec3 SrgbToLinear(vec3 color)
{
	vec3 dark = color / 12.92;
	vec3 bright = pow((color + 0.055) / 1.055, vec3(2.4));
	return mix(bright, dark, lessThanEqual(color, vec3(0.04045)));
}

// How bright a linear color looks.
float Luminance(vec3 color)
{
	return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

// Values that look random but change evenly from pixel to pixel, from 0 to 1. The pixel is
// gl_FragCoord.xy.
float GetPixelNoise(vec2 pixel)
{
	return fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
}

// An R11G11B10F image knows only a few steps between two colors, so a clear sky would show
// stripes. A little noise hides them.
vec3 HideSteps(vec3 color, vec2 pixel)
{
	return color * (1.0 + (GetPixelNoise(pixel) - 0.5) * vec3(1.0 / 64.0, 1.0 / 64.0, 1.0 / 32.0));
}
