// Vertex stage for drawing into one side of a cubemap. u_Face goes from 0 to 5 in the order
// +X, -X, +Y, -Y, +Z, -Z. Call Draw(3).

layout(location = 0) out vec3 v_Direction; // From the center of the cube, not normalized

void main()
{
	vec2 uv = vec2(gl_VertexID & 2, (gl_VertexID << 1) & 2);
	gl_Position = vec4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
	vec2 p = uv * 2.0 - 1.0; // To the right and down in the image
	switch (u_Face)
	{
		case 0u: v_Direction = vec3(1.0, -p.y, -p.x); break;
		case 1u: v_Direction = vec3(-1.0, -p.y, p.x); break;
		case 2u: v_Direction = vec3(p.x, 1.0, p.y); break;
		case 3u: v_Direction = vec3(p.x, -1.0, -p.y); break;
		case 4u: v_Direction = vec3(p.x, -p.y, 1.0); break;
		default: v_Direction = vec3(-p.x, -p.y, -1.0); break;
	}
}
