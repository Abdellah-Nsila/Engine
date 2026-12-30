// Finds out if a point lies in the shadow of the sun. See SunShadow.h.

layout(binding = 0) uniform sampler2DArrayShadow u_ShadowImages;

// Compares with the depth of 2x2 pixels at once.
float CompareShadow(vec2 pixel, float layer, float depth)
{
	return texture(u_ShadowImages, vec4(pixel * u_ShadowSettings.x, layer, depth));
}

// The average of an area around the point, where near pixels count more. Pairs of pixels are
// read together: the position between them sets how much each one counts.
float GetSoftShadow(vec3 place, float layer)
{
	if (u_ShadowSettings.y < 2.0)
		return texture(u_ShadowImages, vec4(place.xy, layer, place.z));

	vec2 position = place.xy / u_ShadowSettings.x - 0.5;
	vec2 f = fract(position);
	vec2 pixel = position - f + 0.5; // The center of a pixel

	vec2 weightA = 3.0 - 2.0 * f;
	vec2 weightC = 1.0 + 2.0 * f;
	vec2 a = pixel - 1.0 + (2.0 - f) / weightA;
	vec2 c = pixel + 1.0 + f / weightC;
	if (u_ShadowSettings.y < 3.0)
	{
		float sum = weightA.y * (weightA.x * CompareShadow(a, layer, place.z) +
								 weightC.x * CompareShadow(vec2(c.x, a.y), layer, place.z));
		sum += weightC.y * (weightA.x * CompareShadow(vec2(a.x, c.y), layer, place.z) +
							weightC.x * CompareShadow(c, layer, place.z));
		return sum / 16.0;
	}

	a -= 1.0;
	c += 1.0;
	vec2 b = pixel + (2.0 + f) / 5.0;
	vec3 weightX = vec3(weightA.x, 5.0, weightC.x);
	vec3 weightY = vec3(weightA.y, 5.0, weightC.y);
	vec3 rows;
	rows.x = dot(weightX, vec3(CompareShadow(vec2(a.x, a.y), layer, place.z),
							   CompareShadow(vec2(b.x, a.y), layer, place.z),
							   CompareShadow(vec2(c.x, a.y), layer, place.z)));
	rows.y = dot(weightX, vec3(CompareShadow(vec2(a.x, b.y), layer, place.z),
							   CompareShadow(vec2(b.x, b.y), layer, place.z),
							   CompareShadow(vec2(c.x, b.y), layer, place.z)));
	rows.z = dot(weightX, vec3(CompareShadow(vec2(a.x, c.y), layer, place.z),
							   CompareShadow(vec2(b.x, c.y), layer, place.z),
							   CompareShadow(vec2(c.x, c.y), layer, place.z)));
	return dot(rows, weightY) / 81.0;
}

// 1 in the light, 0 in the shadow
float GetSunLight(vec3 position, vec3 normal)
{
	// Far away, the shadow fades out.
	float distanceToCamera = 1.0 / gl_FragCoord.w;
	float fade = clamp(distanceToCamera * u_ShadowSettings.w * 10.0 - 9.0, 0.0, 1.0);
	int count = int(u_ShadowSettings.z);
	if (count == 0 || fade >= 1.0)
		return 1.0;

	vec3 rotated = (u_ShadowRotation * vec4(position, 0.0)).xyz;
	vec3 rotatedNormal = (u_ShadowRotation * vec4(normal, 0.0)).xyz;
	// A surface would throw a shadow on itself, because one pixel of the image covers a small
	// area of it. Moving the point a little away from the surface prevents that. Surfaces
	// that face the sun need less.
	float slope = sqrt(clamp(1.0 - rotatedNormal.z * rotatedNormal.z, 0.0, 1.0));
	vec3 offset = rotatedNormal * u_ShadowSettings.x * (0.5 + slope * u_ShadowSettings.y);

	float light = 0.0;
	float total = 0.0;
	for (int i = 0; i < count; i++)
	{
		vec4 cascade = u_ShadowCascades[i];
		vec3 place = rotated * cascade.w + cascade.xyz + offset;
		vec3 fromCenter = abs(place - 0.5);
		float border = 0.5 - max(fromCenter.x, max(fromCenter.y, fromCenter.z)) - 4.0 * u_ShadowSettings.x;
		if (border <= 0.0)
			continue;
		// Close to the border, mix with the next cascade so the change is not visible.
		float part = min(border * 20.0, 1.0) * (1.0 - total);
		light += part * GetSoftShadow(place, float(i));
		total += part;
		if (total >= 1.0)
			break;
	}
	return total > 0.0 ? mix(light / total, 1.0, fade) : 1.0;
}
