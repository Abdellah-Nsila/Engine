// The air around the planet. The numbers for the Earth come from "A Scalable and Production
// Ready Sky and Atmosphere Rendering Technique" by Sebastien Hillaire. All lengths are meters.

const float GroundRadius = 6360.0e3;
const float SpaceRadius = 6460.0e3;
const vec3 AirScattering = vec3(5.802e-6, 13.558e-6, 33.1e-6); // Blue light the most
const float HazeScattering = 3.996e-6;
const float HazeAbsorption = 0.444e-6;
const vec3 OzoneAbsorption = vec3(0.650e-6, 1.881e-6, 0.085e-6);

// How much air, haze and ozone there is, compared with the ground.
vec3 GetDensity(float height)
{
	return vec3(exp(-height / 8000.0), exp(-height / 1200.0) * u_Haze,
				max(0.0, 1.0 - abs(height - 25000.0) / 15000.0));
}

// The part of the light that gets lost per meter
vec3 GetExtinction(vec3 density)
{
	return AirScattering * density.x + (HazeScattering + HazeAbsorption) * density.y + OzoneAbsorption * density.z;
}

// The distance to a sphere around the center of the planet, from a point inside of it
float GetExitDistance(vec3 position, vec3 direction, float radius)
{
	float b = dot(position, direction);
	return -b + sqrt(max(b * b - dot(position, position) + radius * radius, 0.0));
}

// SunlightTable.glsl stores how much sunlight arrives at a height, for each angle of the sun.
// The cosine is 1 if the sun is straight above. Most of the table is for a low sun.
vec2 GetTablePlace(float height, float cosine)
{
	return sqrt(clamp(vec2((cosine + 0.25) / 1.25, height / (SpaceRadius - GroundRadius)), 0.0, 1.0));
}
