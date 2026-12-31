// Data that is the same for everything in one view. All positions are relative to the camera,
// because large coordinates lose their precision on the GPU.

layout(std140, binding = 0) uniform Frame
{
	mat4 u_ViewProjection;
	vec4 u_CameraPosition; // In the world
	vec4 u_SunDirection;   // From a surface to the sun
	vec4 u_SunColor;	   // Contains the intensity
	vec4 u_Environment;	   // Brightness, then the last mip level of the reflections

	// Cells of the light grid per pixel, the scale of its slices, and the number of lights
	vec4 u_LightGrid;

	mat4 u_ShadowRotation;	  // Turns X to the right, Y down and Z to the sun
	vec4 u_ShadowCascades[4]; // Offset, then scale
	vec4 u_ShadowSettings;	  // Size of a pixel, softness, number of cascades, 1 / distance
};
