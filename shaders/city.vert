#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 color;
layout(push_constant) uniform Frame { vec4 c[8]; };
layout(location=0) out vec3 wp; layout(location=1) out vec3 wn; layout(location=2) out vec4 pigment;
void main(){
 float tag=floor(color.a/2.0);vec3 pos=position;
 if(tag==1.0)pos.z+=0.32*sin(c[6].w*.8);
 if(tag==2.0)pos.x+=0.32*sin(c[6].w*.8);
 if(tag==3.0)pos.z+=0.52*sin(c[6].w*.5);
 vec4 q=vec4(pos,1.0);
 vec4 p=vec4(dot(c[0],q),dot(c[1],q),dot(c[2],q),dot(c[3],q));
 gl_Position=vec4(p.x,-p.y,p.z,p.w);
 wp=pos;wn=normal;pigment=vec4(color.rgb,color.a-tag*2.0);
}
