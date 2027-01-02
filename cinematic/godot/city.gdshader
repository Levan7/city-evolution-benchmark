shader_type spatial;
render_mode cull_disabled;
uniform float snow=0.0;
uniform float night=0.0;
uniform float clock=0.0;
varying vec3 position_world;
varying vec3 normal_world;
void vertex(){
 // UV.x is the original game's vehicle animation tag.
 if(UV.x > 0.5 && UV.x < 1.5) VERTEX.z += .32*sin(clock*.8);
 if(UV.x > 1.5 && UV.x < 2.5) VERTEX.x += .32*sin(clock*.8);
 if(UV.x > 2.5 && UV.x < 3.5) VERTEX.z += .52*sin(clock*.5);
 if(UV.x > 3.5 && UV.x < 4.5) VERTEX.y += .42*sin(clock*1.2);
 if(UV.x > 4.5 && UV.x < 5.5){
  float p=clamp(clock/25.0,0.0,1.0);
  VERTEX+=vec3(1.4*sin(p*10.6814),3.1+.6*sin(p*14.4513),-17.0+39.0*p);
 }
 position_world = (MODEL_MATRIX * vec4(VERTEX,1.0)).xyz;
 normal_world = normalize(MODEL_NORMAL_MATRIX * NORMAL);
}
void fragment(){
 float tag=COLOR.a*2.0;
 vec3 wp=position_world;
 vec3 n=normalize(normal_world);
 float masonry=(1.0-smoothstep(.32,.83,abs(n.y)))*(1.0-step(.91,tag));
 vec2 uv = abs(n.x)>abs(n.z)?wp.zy:wp.xy;
 vec2 cells=fract(vec2(uv.x*4.0+floor(uv.y*7.0)*.5,uv.y*7.0));
 float seam=1.0-smoothstep(.018,.09,min(min(cells.x,1.0-cells.x),min(cells.y,1.0-cells.y)));
 float mineral=sin(wp.x*11.0+wp.z*13.0)*cos(wp.y*17.0-wp.z*6.0);
 float road=step(.21,tag)*(1.0-step(.29,tag));
 float window=step(.495,tag)*(1.0-step(.53,tag));
 float snow_cover=snow*smoothstep(.2,.85,n.y)*(1.0-.82*road);
 vec3 color=COLOR.rgb*(.90+.10*mineral)*(1.0-.16*seam*masonry);
 ALBEDO=mix(color,vec3(.73,.81,.89),snow_cover*.88);
 float height=(.018*mineral+.038*masonry*(1.0-seam))*(1.0-window);
 vec3 dx=dFdx(VERTEX),dy=dFdy(VERTEX);
 vec3 a=cross(dy,NORMAL),b=cross(NORMAL,dx);
 float det=dot(dx,a);
 NORMAL=normalize(max(abs(det),.00001)*NORMAL-sign(det)*(dFdx(height)*a+dFdy(height)*b));
 ROUGHNESS=mix(.85,.28,window);
 SPECULAR=.38;
 float marker=step(.68,tag)*(1.0-step(.74,tag));
 EMISSION=window*night*vec3(2.8,1.4,.32)+marker*vec3(1.9,.85,.18);
}
