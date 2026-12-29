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
