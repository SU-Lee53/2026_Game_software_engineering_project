#version 130
out vec2 v_Uv;
out vec3 v_Position;
void main()
{
	v_Uv = gl_MultiTexCoord0.xy;
	v_Position = gl_Vertex.xyz;
	gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
}
