// A cube with an image on every side and simple light from above.

layout(std140, binding = 0) uniform Object
{
	mat4 u_ViewProjection;
	mat4 u_Model;
};

#type vertex
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec3 a_Normal;
layout(location = 2) in vec2 a_UV;

layout(location = 0) out vec3 v_Normal;
layout(location = 1) out vec2 v_UV;

void main()
{
	v_Normal = mat3(u_Model) * a_Normal;
	v_UV = a_UV;
	gl_Position = u_ViewProjection * u_Model * vec4(a_Position, 1.0);
}

#type fragment
layout(binding = 8) uniform sampler2D u_Image;

layout(location = 0) in vec3 v_Normal;
layout(location = 1) in vec2 v_UV;
layout(location = 0) out vec4 o_Color;

void main()
{
	vec3 lightDirection = normalize(vec3(0.4, 1.0, 0.6));
	float light = max(dot(normalize(v_Normal), lightDirection), 0.0) * 0.85 + 0.15;
	o_Color = vec4(texture(u_Image, v_UV).rgb * light, 1.0);
}
