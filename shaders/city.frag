#version 450
layout(push_constant) uniform Frame { vec4 c[8]; };
layout(location=0) in vec3 wp; layout(location=1) in vec3 wn; layout(location=2) in vec4 pigment; layout(location=0) out vec4 outColor;
void main(){
 vec3 n=normalize(wn);vec3 col=pigment.rgb;
 float grain=0.97+0.03*sin(wp.x*7.3+wp.z*9.1)*sin(wp.y*8.2-wp.z*5.7);
 float water=step(1.4,pigment.a);
 float wave=0.65*sin(wp.x*6.0+wp.z*2.2+c[6].w*2.0)+0.35*cos(wp.z*8.0+wp.x*3.1-c[6].w*1.7);
 col=mix(col,col+vec3(0.028,0.055,0.07)*wave,water);
 float road=step(0.21,pigment.a)*(1.0-step(0.28,pigment.a));
 float snow=c[7].x*smoothstep(0.18,0.85,n.y)*(1.0-water)*(1.0-road*.82);
 col=mix(col,vec3(.80,.86,.91),snow*.88);
 float lit=(.38+.62*max(dot(n,c[4].xyz),0.0))*c[4].w;
 float amber=step(.50,pigment.a)*(1.0-step(.52,pigment.a))*c[7].y;
 vec3 shade=col*grain*lit+amber*vec3(.62,.36,.11);
 shade+=water*pow(max(dot(reflect(-c[4].xyz,n),normalize(c[6].xyz-wp)),0.0),24.0)*c[4].w*.4;
 float fog=clamp(length(c[6].xyz-wp)*c[5].w,0.0,.85);
 outColor=vec4(mix(shade,c[5].rgb,fog),1.0);
}
