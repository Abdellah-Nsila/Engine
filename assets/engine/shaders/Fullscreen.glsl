// The vertex stage of effects that cover the whole target. It needs no vertex buffer:
// call Draw(3). One large triangle is faster than two that form a rectangle.

layout(location = 0) out vec2 v_UV; // (0, 0) is the top left corner.

void main()
{
	v_UV = vec2(gl_VertexID & 2, (gl_VertexID << 1) & 2);
	gl_Position = vec4(v_UV.x * 2.0 - 1.0, 1.0 - v_UV.y * 2.0, 0.0, 1.0);
}
