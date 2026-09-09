#version 120
varying vec2 v_UV;
void main()
{
	gl_Position = gl_Vertex;
	v_UV = gl_MultiTexCoord0.xy;
}
