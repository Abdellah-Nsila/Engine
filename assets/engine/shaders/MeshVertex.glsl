// The vertex stage for everything that Renderer3D draws.
// DEPTH_ONLY leaves out what shadows do not need. ALPHA_MASK then adds the UVs again.

struct Object
{
	vec4 Rows[3]; // The transform, without its last row (0, 0, 0, 1)
	vec4 Color;
};

layout(std430, binding = 0) readonly buffer Objects
{
	Object b_Objects[];
};

layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec2 a_Normal; // See PackDirection in Mesh.cpp
layout(location = 2) in vec4 a_Tangent;
layout(location = 3) in vec2 a_UV;
layout(location = 4) in vec4 a_Color;
layout(location = 8) in uint a_Object;

#ifndef DEPTH_ONLY
layout(location = 0) out vec3 v_Position; // Relative to the camera
layout(location = 1) out vec3 v_Normal;
layout(location = 2) out vec4 v_Tangent;
layout(location = 5) flat out float v_Side; // -1 for mirrored objects
#endif
#if !defined(DEPTH_ONLY) || defined(ALPHA_MASK)
layout(location = 3) out vec2 v_UV;
layout(location = 4) out vec4 v_Color;
#endif

vec3 UnpackDirection(vec2 square)
{
	vec3 direction = vec3(square, 1.0 - abs(square.x) - abs(square.y));
	float fold = max(-direction.z, 0.0);
	direction.xy += mix(vec2(fold), vec2(-fold), greaterThanEqual(direction.xy, vec2(0.0)));
	return normalize(direction);
}

// Also works for a vector without a length, which a flattened object can have.
vec3 NormalizeSafely(vec3 direction)
{
	return direction * inversesqrt(max(dot(direction, direction), 1.0e-30));
}

void main()
{
	Object object = b_Objects[a_Object];
	vec4 position = vec4(a_Position, 1.0);
	position.xyz = vec3(dot(object.Rows[0], position), dot(object.Rows[1], position), dot(object.Rows[2], position));
	gl_Position = u_ViewProjection * position;

#ifndef DEPTH_ONLY
	v_Position = position.xyz;
	mat3 transform = transpose(mat3(object.Rows[0].xyz, object.Rows[1].xyz, object.Rows[2].xyz));
	// Normals stay at a right angle to the surface, also when an object is stretched. A
	// mirrored object would turn them around, so the sign corrects that.
	mat3 normalTransform = mat3(
		cross(transform[1], transform[2]), cross(transform[2], transform[0]), cross(transform[0], transform[1]));
	float side = dot(transform[0], normalTransform[0]) < 0.0 ? -1.0 : 1.0;
	v_Side = side;
	v_Normal = NormalizeSafely(normalTransform * UnpackDirection(a_Normal)) * side;
	v_Tangent = vec4(NormalizeSafely(transform * a_Tangent.xyz), a_Tangent.w * side);
#endif
#if !defined(DEPTH_ONLY) || defined(ALPHA_MASK)
	v_UV = a_UV;
	v_Color = a_Color * object.Color;
#endif
}
