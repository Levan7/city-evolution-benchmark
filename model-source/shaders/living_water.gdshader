// SPDX-License-Identifier: GPL-2.0-or-later
// City Evolution's original tile-aware water. No external shader/assets,
// screen/depth copies, transparent passes, reflection buffers or FFT.
shader_type spatial;
render_mode cull_disabled, diffuse_burley, specular_schlick_ggx;

uniform float rain_amount : hint_range(0.0, 1.0) = 0.0;
uniform float detail : hint_range(0.0, 1.0) = 1.0;
uniform sampler2D cloud_map : repeat_enable, filter_linear_mipmap;
uniform float cloud_cover = 0.0;
uniform vec2 cloud_drift = vec2(0.0);
uniform float dusk = 0.0;
varying vec2 world_xz;
varying vec2 tile_xz;
varying float banks;
varying vec3 wave_normal;

vec3 to_linear(vec3 c) {
	return mix(c/12.92, pow((max(c,vec3(0.0))+0.055)/1.055,vec3(2.4)),step(vec3(0.04045),c));
}

// Continuous small-amplitude waves, including their analytical derivatives.
// Two long swells and a tiny crossing ripple. Maximum lift < 0.03 tile.
vec3 waves(vec2 p, float clock) {
	vec2 k1=vec2(2.9,1.7);
	vec2 k2=vec2(-2.3,4.4);
	vec2 k3=vec2(8.1,-5.0);
	float a=dot(p,k1)-clock*1.8;
	float b=dot(p,k2)+clock*1.35;
	float c=dot(p,k3)-clock*2.4;
	vec3 amplitudes=vec3(0.012,0.008,0.004)*(1.0+rain_amount*0.2);
	float height=dot(amplitudes,vec3(sin(a),sin(b),sin(c)));
	vec2 slope=amplitudes.x*k1*cos(a)+amplitudes.y*k2*cos(b)+amplitudes.z*k3*cos(c);
	return vec3(height,slope);
}

void vertex(){
	tile_xz=VERTEX.xz;
	world_xz=(MODEL_MATRIX*vec4(VERTEX,1.0)).xz;
	banks=floor(INSTANCE_CUSTOM.g*15.0+0.5);
	VERTEX.y=-0.048;
	wave_normal=vec3(0.0,1.0,0.0);
	if(detail>0.5) {
		vec3 w=waves(world_xz,TIME);
		VERTEX.y+=w.x;
		wave_normal=normalize(vec3(-w.y,1.0,-w.z));
	}
}

void fragment(){
	// The native neighbour bits describe actual land/water boundaries, not
	// the camera depth. Never generate a foam line on an open-water tile edge.
	float bank=2.0;
	if(mod(banks,2.0)>0.5) bank=min(bank,0.5-tile_xz.x);
	if(mod(floor(banks/2.0),2.0)>0.5) bank=min(bank,0.5-tile_xz.y);
	if(mod(floor(banks/4.0),2.0)>0.5) bank=min(bank,0.5+tile_xz.x);
	if(mod(floor(banks/8.0),2.0)>0.5) bank=min(bank,0.5+tile_xz.y);
	bank=max(bank,0.0);
	float shallow=1.0-smoothstep(0.03,0.49,bank);
	vec3 tint=mix(vec3(0.16,0.32,0.47),vec3(0.25,0.43,0.43),shallow*0.72);
	NORMAL=normalize((VIEW_MATRIX*vec4(wave_normal,0.0)).xyz);
	float foam=0.0;
	if(detail>0.5) {
		// Offset the banks' travelling fronts with irregular wavelets.
		vec2 p=world_xz;
		float ripple=sin(dot(p,vec2(9.7,6.2))-TIME*2.2);
		float cross_ripple=sin(dot(p,vec2(-5.4,13.9))+TIME*1.55);
		float interference=0.55*ripple+0.45*cross_ripple;
		// Fine normal ripples supply moving light highlights at close zoom.
		vec3 fine=vec3(0.022*ripple,0.0,0.021*cross_ripple);
		NORMAL=normalize(NORMAL+(VIEW_MATRIX*vec4(fine,0.0)).xyz);
		float sky_glance=pow(1.0-clamp(dot(NORMAL,VIEW),0.0,1.0),3.0);
		tint=mix(tint,vec3(0.45,0.63,0.71),sky_glance*0.29);
		tint+=vec3(0.022,0.027,0.030)*interference;
		if(bank<0.49) {
			// Inward-travelling wave front: grows offshore, breaks near the
			// bank, then fades as wash at the waterline. Broken, not neon outlines.
			float uneven=0.045*interference+0.026*sin(dot(p,vec2(4.9,-3.2)));
			float travel=fract(TIME*0.46+bank*2.1+uneven);
			float crest=smoothstep(0.66,0.86,travel)*(1.0-smoothstep(0.86,0.99,travel));
			float wash=(1.0-smoothstep(0.01,0.075,bank))*(0.09+0.25*crest);
			float taper=1.0-smoothstep(0.22,0.48,bank);
			foam=clamp((crest*0.45+wash)*taper*(0.58+0.42*interference),0.0,0.54);
			// A faint moving pattern in the shallows, suggesting submerged light.
			tint+=vec3(0.015,0.030,0.025)*shallow*pow(max(0.0,interference),2.0);
		}
		if(rain_amount>0.02) {
			vec2 cells=p*3.0;
			vec2 cell=floor(cells);
			float stagger=fract(dot(cell,vec2(0.6180339,0.381966)));
			float age=fract(TIME*0.92+stagger);
			float ring=1.0-smoothstep(0.010,0.045,abs(length(fract(cells)-0.5)-age*0.46));
			tint+=vec3(0.055,0.077,0.086)*ring*(1.0-age)*rain_amount;
		}
	}
	tint=mix(tint,vec3(0.74,0.82,0.81),foam);
	if(cloud_cover>0.04 && dusk<0.98) {
		float shade=texture(cloud_map,(world_xz+vec2(-5.0,3.0))*0.018-cloud_drift).r;
		shade=smoothstep(mix(0.77,0.30,cloud_cover),mix(0.77,0.30,cloud_cover)+0.17,shade);
		tint*=1.0-shade*cloud_cover*(1.0-dusk)*0.15;
	}
	tint=clamp(tint*(1.0-rain_amount*0.14),vec3(0.0),vec3(0.95));
	ALBEDO=OUTPUT_IS_SRGB ? tint : to_linear(tint);
	ROUGHNESS=mix(0.42,0.84,foam);
	SPECULAR=0.22;
}
