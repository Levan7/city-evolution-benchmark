# SPDX-License-Identifier: GPL-2.0-or-later
# Models are assembled in local coordinates, centered on a one-unit parcel.
extends RefCounted
const STONE = 0xd5bb96
const IVORY = 0xece0c4
const OAK = 0x71422e
const GLASS = 0x274655
# Window pigment is separate from tinted equipment / vehicle / solar glass.
const WINDOW = 0x1274655
# Vehicle lamps have their own night-only emission, not Christmas twinkle.
const HEADLAMP = 0x1ffe0a1
const TAILLAMP = 0x1e34a34
const NAV_GREEN = 0x13dbb72
const SLATE = 0x64686c
const TERRACOTTA = 0xbf5232
const COPPER = 0x48837e
const GOLD = 0xe3a647
const HEDGE = 0x506f32
const PATH = 0xb9a48a
var cache := {}
var verts := PackedVector3Array()
var normals := PackedVector3Array()
var colors := PackedColorArray()
var indices := PackedInt32Array()
var wind_vertices:=PackedFloat32Array()
var wind_root:=Vector3.ZERO
var wind_height:=0.0
var wind_has_weight:=false
var mat := ShaderMaterial.new()
var water_mat := ShaderMaterial.new()
const WATER_SHADER=preload("res://shaders/living_water.gdshader")
var painting := Transform3D.IDENTITY
var palette := {}

func _init():
	var shader := Shader.new()
	shader.code = """
shader_type spatial;
render_mode cull_disabled, specular_schlick_ggx;
uniform float snow = 0.0;
uniform int visual_season = 2;
// Raw authored pigments and detail textures. Output conversion is kept
// separate from all masks, so texture decoding cannot change snow coverage.
uniform sampler2D grass_texture : repeat_enable, filter_linear_mipmap;
uniform sampler2D slate_texture : repeat_enable, filter_linear_mipmap;
uniform sampler2D brick_texture : repeat_enable, filter_linear_mipmap;
uniform sampler2D cobbles_texture : repeat_enable, filter_linear_mipmap;
uniform sampler2D wood_texture : repeat_enable, filter_linear_mipmap;
uniform sampler2D redroof_texture : repeat_enable, filter_linear_mipmap;
uniform sampler2D lamp_field : repeat_disable, filter_linear;
uniform float lamp_extent = 1.0;
uniform float lamp_strength = 0.0;
uniform float relief_lighting = 0.0;
uniform float dusk = 0.0;
uniform float holiday_glow = 0.0;
uniform float wetness = 0.0;
uniform float wind_strength = 0.0;
uniform float cloud_cover = 0.0;
uniform vec2 cloud_drift = vec2(0.0);
uniform sampler2D cloud_map : repeat_enable, filter_linear_mipmap;
varying float up;
varying vec3 wp;
varying float powered;
varying float vacant;
varying float house_seed;
varying float model_base;
void vertex(){
	model_base = MODEL_MATRIX[3].y;
	powered = INSTANCE_CUSTOM.r;
	vacant = INSTANCE_CUSTOM.b;
	house_seed = fract(sin(dot(MODEL_MATRIX[3].xz,vec2(12.9898,78.233)))*43758.5453);
	up = normalize(MODEL_NORMAL_MATRIX * NORMAL).y;
	wp = (MODEL_MATRIX*vec4(VERTEX,1.)).xyz;
	// Custom vertex weights are set only for rooted vegetation, including
	// tree trunks and crops. All components of a tree share one root/phase.
	// Use the undisplaced position for material sampling, so snow stays put.
	if(CUSTOM0.x>0.001 && wind_strength>0.001){
		vec3 root=(MODEL_MATRIX*vec4(CUSTOM0.y,0.0,CUSTOM0.z,1.0)).xyz;
		float gust=0.58+0.34*sin(TIME*1.8+dot(root.xz,vec2(0.31,0.24)))+0.12*sin(TIME*3.7+root.z*0.66);
		VERTEX.xz+=vec2(1.0,0.42)*(CUSTOM0.x*wind_strength*gust);
	}
}
vec3 srgb_to_linear(vec3 c){
	return mix(c/12.92,pow((max(c,vec3(0.0))+0.055)/1.055,vec3(2.4)),step(vec3(0.04045),c));
}
vec3 linear_to_srgb(vec3 c){
	return mix(c*12.92,1.055*pow(max(c,vec3(0.0)),vec3(1.0/2.4))-0.055,step(vec3(0.0031308),c));
}
// Continuous, non-repeating world-space value noise. Grass detail used as
// the snow mask previously produced muddy repeated streaks on terrain and trees.
float snow_hash(vec2 p){
	vec3 h=fract(vec3(p.xyx)*0.1031);
	h+=dot(h,h.yzx+33.33);
	return fract((h.x+h.y)*h.z);
}
float snow_noise(vec2 p){
	vec2 cell=floor(p);
	vec2 f=fract(p);
	f=f*f*(3.0-2.0*f);
	return mix(mix(snow_hash(cell),snow_hash(cell+vec2(1.0,0.0)),f.x),
		mix(snow_hash(cell+vec2(0.0,1.0)),snow_hash(cell+vec2(1.0)),f.x),f.y);
}
void fragment(){
	float grain = texture(grass_texture,(wp.xz+wp.yy*0.46)*1.36).g;
	vec4 pigment = vec4(UV,UV2);
	vec3 tint = pigment.rgb*(0.93+0.13*grain);
	vec2 uv = wp.xz*2.0;
	if(abs(up)<0.6) uv=vec2(wp.x+wp.z,wp.y)*3.5;
	float tex=1.;
	if(pigment.a>0.90 && pigment.a<0.96) {
		vec3 g=texture(grass_texture,wp.xz*1.8).rgb;
		tint=mix(tint,g,0.62)*vec3(0.91,0.94,1.04);
	}
	if(pigment.a>0.80 && pigment.a<0.88) tex=0.65+dot(texture(slate_texture,uv).rgb,vec3(0.26,0.53,0.21))*0.72;
	if(pigment.a>0.69 && pigment.a<0.78) tex=0.70+dot(texture(brick_texture,uv).rgb,vec3(0.3,0.5,0.2))*0.66;
	if(pigment.a>0.59 && pigment.a<0.69) tex=0.72+dot(texture(redroof_texture,uv).rgb,vec3(0.3,0.5,0.2))*0.65;
	if(pigment.a>0.40 && pigment.a<0.49) tex=0.65+dot(texture(cobbles_texture,uv).rgb,vec3(0.3,0.5,0.2))*0.72;
	if(pigment.a>0.25 && pigment.a<0.29) tex=0.66+texture(cobbles_texture,uv*0.48).r*0.75;
	if(pigment.a>0.29 && pigment.a<0.39) tex=0.72+dot(texture(wood_texture,uv).rgb,vec3(0.3,0.5,0.2))*0.65;
	tint*=tex;
	// Restore visible winter texture and substantial snow on vegetation
	// and roof slopes. Broad drifts stay continuous across terrain parcels.
	float winter=smoothstep(0.06,0.88,snow);
	float cover=smoothstep(0.18,0.82,up)*winter;
	bool foliage=pigment.a>0.14 && pigment.a<0.19;
	bool ground=pigment.a>0.90 && pigment.a<0.96;
	bool bare=pigment.a>0.195 && pigment.a<0.215;
	bool roof=pigment.a>0.59 && pigment.a<0.89;
	bool road=pigment.a>0.40 && pigment.a<0.49;
	bool path=pigment.a>0.25 && pigment.a<0.29;
	float drift=0.0;
	if(winter>0.001 && !foliage && !(pigment.a>0.96 && pigment.a<0.995)){
		drift=snow_noise(wp.xz*0.32);
		if(ground || bare)
			drift=0.68*drift+0.32*snow_noise(wp.xz*1.1+vec2(3.2,1.7));
	}
	float snow_patch=smoothstep(0.23,0.68,drift+snow*0.14);
	float frost_grain=(grain-0.45)*0.13;
	vec3 fresh=vec3(0.81,0.85,0.85)+frost_grain;
	if(ground){
		if(visual_season==1) tint=mix(tint,vec3(0.55,0.76,0.34),0.29);
		if(visual_season==3) tint=mix(tint,vec3(0.73,0.53,0.22),0.46);
		if(visual_season==0) tint=mix(tint,vec3(0.55,0.61,0.51),0.54);
	}
	if(ground || bare) {
		// At deep winter, both empty-terrain kinds share one frosted ground
		// palette and mask. No mismatched bright/dark tile chessboard.
		vec3 frost_grass=vec3(0.56,0.64,0.57)+(grain-0.45)*0.15;
		vec3 winter_ground=mix(frost_grass,fresh,0.64+0.33*snow_patch);
		tint=mix(tint,winter_ground,cover);
	} else if(foliage) {
		float leaf=winter>0.001 ? snow_noise(wp.xz*3.2+wp.y*vec2(0.92,1.35)) : grain;
		float canopy_patch=smoothstep(0.25,0.67,leaf+snow*0.12);
		// Sloping evergreen boughs must collect snow, not just tiny flat tips.
		// Undersides remain deep green; light and shadow define snowy crowns.
		float cap=pigment.a>0.17 ? smoothstep(0.13,0.65,up) : smoothstep(0.22,0.78,up);
		vec3 leaf_green=pigment.rgb*mix(0.88,1.13,leaf);
		// Keep the conifers evergreen and vary deciduous crowns per parcel.
		if(pigment.a<0.17){
			if(visual_season==1) leaf_green+=vec3(0.09,0.16,0.025);
			if(visual_season==3){
				vec3 autumn=mix(vec3(0.75,0.24,0.08),vec3(0.94,0.69,0.16),house_seed);
				leaf_green=mix(leaf_green,autumn*(0.57+0.68*leaf_green.g),0.88);
			}
			if(visual_season==0) leaf_green=mix(leaf_green,vec3(0.35,0.41,0.38),0.46);
		}
		float crown=winter*cap*(0.54+0.42*canopy_patch);
		tint=mix(leaf_green,vec3(0.82,0.87,0.87)+(leaf-0.5)*0.09,crown);
	} else if(roof) {
		// Distinct white ridges and snow-covered pitched roofs with texture.
		float roofpatch=smoothstep(0.17,0.65,drift+snow*0.20);
		vec3 roof_snow=fresh*(0.89+0.11*tex);
		tint=mix(tint,roof_snow,cover*(0.55+roofpatch*0.39));
	} else if(path) {
		tint=mix(tint,fresh,cover*(0.16+snow_patch*0.22));
	} else if(road) {
		tint=mix(tint,fresh,cover*0.12);
	} else if(pigment.a>0.96 && pigment.a<0.995) {
		// Holiday colors are never painted over by snow.
	} else if(pigment.a<0.10 || pigment.a>0.21) {
		tint=mix(tint,fresh,cover*snow_patch*0.22);
	}

	// Wet pavement and roofs retain their grain while darkening and reflecting
	// a stylized cool sky sheen. Only the appropriate surfaces get specular
	// highlights; there is no screen copy or expensive planar reflection.
	float wet=wetness*(1.0-winter)*smoothstep(0.28,0.78,up);
	ROUGHNESS=0.86;
	SPECULAR=0.0;
	if(wet>0.001 && (road || path || roof)){
		float puddle=smoothstep(0.39,0.68,snow_noise(wp.xz*1.75+vec2(1.3,0.6)));
		tint*=1.0-wet*(0.19+0.15*puddle);
		float glance=pow(1.0-clamp(dot(normalize(NORMAL),normalize(VIEW)),0.0,1.0),2.0);
		tint=mix(tint,vec3(0.50,0.61,0.68),wet*(0.10+0.22*glance)*(0.5+0.5*puddle));
		ROUGHNESS=mix(0.86,0.23,wet*(0.55+0.45*puddle));
		SPECULAR=wet*(0.24+0.32*puddle);
	}
	// Lightweight drifting cloud shadow, matching the overhead cloud layer.
	if(cloud_cover>0.04 && dusk<0.98 && pigment.a<0.96){
		float shade=texture(cloud_map,(wp.xz+vec2(-5.0,3.0))*0.018-cloud_drift).r;
		shade=smoothstep(mix(0.77,0.30,cloud_cover),mix(0.77,0.30,cloud_cover)+0.17,shade);
		tint*=1.0-shade*cloud_cover*(1.0-dusk)*0.15;
	}

	// Decorative fountains/ponds keep a small animated glint, while real
	// map water uses its dedicated material and never enters the snow path.
	if(pigment.a>0.10 && pigment.a<0.14 && up>0.6) {
		float ripple=0.5+0.5*sin(wp.x*24.0+wp.z*17.0-TIME*2.2);
		tint=mix(vec3(0.18,0.34,0.48),vec3(0.38,0.56,0.63),ripple*0.35);
	}

	tint=clamp(tint,vec3(0.0),vec3(0.94));
	ALBEDO=OUTPUT_IS_SRGB ? tint : srgb_to_linear(tint);
	float lamp_y=relief_lighting>0.5 ? (pigment.a>0.90 || abs(pigment.a-0.205)<0.005 ? 0.0 : max(0.0,wp.y-model_base)) : wp.y;
	if(lamp_strength>0.001 && lamp_y<2.1){
		vec3 lamps=texture(lamp_field,(wp.xz+vec2(0.5))/lamp_extent).rgb;
		float falloff=1.0-smoothstep(0.42,2.1,lamp_y);
		vec3 lit=tint*lamps*lamp_strength*falloff*0.95;
		EMISSION=OUTPUT_IS_SRGB ? lit : srgb_to_linear(lit);
	}
	if(pigment.a>0.96 && pigment.a<0.995){
		float twinkle=0.88+0.12*sin(TIME*2.7+wp.x*4.2+wp.z*3.1);
		vec3 emission_linear=srgb_to_linear(pigment.rgb)*(0.32+holiday_glow*3.10)*twinkle;
		EMISSION=OUTPUT_IS_SRGB ? linear_to_srgb(emission_linear) : emission_linear;
	} else if(pigment.a>0.565 && pigment.a<0.595){
		vec3 lamp=srgb_to_linear(pigment.rgb)*smoothstep(0.15,0.72,dusk)*2.75;
		EMISSION=OUTPUT_IS_SRGB ? linear_to_srgb(lamp) : lamp;
	} else if(pigment.a>0.49 && pigment.a<0.53){
		// All inhabited-era buildings can use oil/candle light even before power.
		// Powered windows are brighter; pane lighting is independent of camera,
		// weather, point-light budget and the street lamp field.
		float evening=smoothstep(0.18,0.83,dusk);
		vec3 warm=mix(vec3(1.0,0.59,0.24),vec3(1.0,0.83,0.53),house_seed);
		vec3 emission_linear=srgb_to_linear(warm)*evening*(1.0-clamp(vacant,0.,1.))*mix(1.02,2.00,clamp(powered,0.,1.));
		EMISSION=OUTPUT_IS_SRGB ? linear_to_srgb(emission_linear) : emission_linear;
	}
}
"""
	mat.shader = shader
	water_mat.shader=WATER_SHADER
	for p in {"grass_texture":"grass","slate_texture":"slate","brick_texture":"brick","cobbles_texture":"cobbles","wood_texture":"wood","redroof_texture":"terracotta"}:
		mat.set_shader_parameter(p,load("res://assets/materials/"+{"grass_texture":"grass","slate_texture":"slate","brick_texture":"brick","cobbles_texture":"cobbles","wood_texture":"wood","redroof_texture":"terracotta"}[p]+".png"))

func paint(c:int) -> Color:
	if not palette.has(c):
		var col := Color.hex(((c & 0xffffff)<<8)|255)
		if c in [0xff735d,0xffdc86,0x78e9b4,0x82c8ff,0xffb8d1]: col.a = 0.98
		elif c == WINDOW: col.a = 0.51
		elif c in [HEADLAMP,TAILLAMP,NAV_GREEN]:col.a=0.58
		elif c == GLASS: col.a = 0.55
		elif c == 0x3c66a5: col.a = 0.12
		elif c == 0xb0aa91: col.a = 0.205
		elif c in [0x52565b,0x6c6156]: col.a = 0.22
		elif c in [0x577139,0x85a352,0x88ac59,0x87a957,0x84a854,0x91b15e,0x709939]: col.a=0.93
		elif c in [0x354c3a,0x425b45,0x546d50,0x687f5c,HEDGE,0x757e44,0x516639,0x8b984f,0xcdd1a5,0x839465,0x456127,0x70883d,0x57742c,0x849b3e,0x354d2a,0x5e7336,0x606a3c,0x93904a]: col.a=0.16
		elif c in [0x334631,0x42593a,0x577049,0x66774b,0x33542e,0x294c36,0x3e673e,0x5b7849]: col.a=0.18
		elif c in [0x9f8a62,0x846346,0x6c5038,PATH]: col.a=0.27
		elif c in [SLATE,0x767735,0x8c8a81,0x65716c]: col.a=0.84
		elif c==TERRACOTTA: col.a=0.64
		elif c in [0xb16c50,0xb16a4c,0xb7503d,0xa44831]: col.a=0.74
		elif c==0x66666a: col.a=0.44
		elif c==OAK: col.a=0.34
		palette[c] = col
	return palette[c]

# Counterclockwise coordinates supply outward normals. Godot uses clockwise front faces.
func face(a:Vector3,b:Vector3,c:Vector3,d:Vector3,col:int):
	var first := verts.size()
	var n := (painting.basis.inverse().transposed()*((b-a).cross(c-a))).normalized()
	for p:Vector3 in [a,b,c,d]:
		var point:=painting*p
		verts.push_back(point)
		var weight:=0.0
		if wind_height>0.0:
			var h:=clampf((point.y-wind_root.y)/wind_height,0.0,1.0)
			weight=h*h*minf(0.085,wind_height*0.075)
			wind_has_weight=wind_has_weight or weight>0.0
		wind_vertices.append_array([weight,wind_root.x,wind_root.z,0.0])
		normals.push_back(n)
		colors.push_back(paint(col))
	indices.append_array([first,first+2,first+1])
	if c!=d: indices.append_array([first,first+3,first+2])

# x,z locate the center. y is the bottom.
func box(x:float,z:float,y:float,w:float,l:float,h:float,c:int):
	var a:=Vector3(x-w/2,y,z-l/2)
	var b:=a+Vector3.RIGHT*w
	var d:=a+Vector3.BACK*l
	var e:=b+Vector3.BACK*l
	var u:=Vector3.UP*h
	face(a+u,d+u,e+u,b+u,c)
	if h<=0: return
	face(d,e,e+u,d+u,c)
	face(b,a,a+u,b+u,c)
	face(a,d,d+u,a+u,c)
	face(e,b,b+u,e+u,c)
	face(a,b,e,d,c)

func round_part(x:float,z:float,y:float,r:float,top:float,h:float,c:int,sides:=8):
	var o:=Vector3(x,y,z)
	var peak:=o+Vector3.UP*h
	for j in sides:
		var a:=Vector3(cos(TAU*j/sides),0,sin(TAU*j/sides))
		var b:=a.rotated(Vector3.UP,-TAU/sides)
		face(o+b*r,o+a*r,peak+a*top,peak+b*top,c)
		if top>0: face(peak,peak+b*top,peak+a*top,peak+a*top,c)

func roof(x:float,z:float,y:float,w:float,l:float,h:float,c:int,ridge:=0.55):
	var a:=Vector3(x-w/2,y,z-l/2)
	var b:=a+Vector3.RIGHT*w
	var d:=a+Vector3.BACK*l
	var e:=b+Vector3.BACK*l
	var p:=Vector3(x-w*ridge/2,y+h,z)
	var q:=Vector3(x+w*ridge/2,y+h,z)
	face(d,e,q,p,c)
	face(b,a,p,q,c)
	face(a,d,p,p,c)
	face(e,b,q,q,c)
	box(x,z,y-0.013,w,l,0.014,OAK)
	if w>0.32:
		box(x,z,y+h,w*ridge+0.026,0.022,0.016,c)
		for i in range(1,5):
			var t:=i/5.0
			for side in [-1,1]:
				box(x,z+side*l*(1-t)/2,y+h*t,w*(1-t*(1-ridge)),0.009,0.008,c)

func shrub(x:float,z:float,y:float,r:float,c:int):
	var saved_height:=wind_height
	var saved_root:=wind_root
	# Only actual green shrubs receive a root; decorative snowmen, stones,
	# hats, flames and snowballs also use this geometry helper.
	if wind_height<=0.0 and paint(c).a>0.14 and paint(c).a<0.19:
		wind_root=painting*Vector3(x,y,z)
		wind_height=r*1.66
	round_part(x,z,y,r*0.56,r,r*0.68,c,7)
	round_part(x,z,y+r*0.68,r,r*0.50,r*0.76,c,7)
	round_part(x,z,y+r*1.44,r*0.50,0,r*0.22,c,7)
	wind_height=saved_height
	wind_root=saved_root

func tree(x:float,z:float,s:float,style:int):
	# The reference tree tiles are leafy deciduous clusters, with textured,
	# irregular crowns. Match the three source densities rather than conifers.
	var saved_height:=wind_height
	var saved_root:=wind_root
	var trunks:=style+1
	for t in trunks:
		var tx:float=x+(0.18*minf(s,1.0)*cos(t*TAU/3.0) if trunks>1 else 0.0)
		var tz:float=z+(0.18*minf(s,1.0)*sin(t*TAU/3.0) if trunks>1 else 0.0)
		var h:float=s*(1.0-0.12*t)
		wind_root=painting*Vector3(tx,0,tz)
		wind_height=h
		round_part(tx,tz,0,h*0.045,h*0.021,h*0.64,OAK,7)
		for j in 7:
			var level:float=j/7.0
			var rr:float=h*(0.241-0.085*level)
			var shift:float=h*0.187*sin(PI*level)
			var theta:float=j*2.399+t
			shrub(tx+cos(theta)*shift,tz+sin(theta)*shift,h*(0.24+level*0.48),rr,[0x354c3a,0x425b45,0x546d50,0x687f5c][j%4])
	wind_height=saved_height
	wind_root=saved_root

func plot():
	box(0,0,0,0.986,0.986,0.024,PATH)
	box(0,0,0.024,0.93,0.93,0.009,0x85a352)
	box(0,0.27,0.034,0.18,0.45,0.006,0xe2d2ad)
	for i in 4:
		var saved:=painting
		painting=painting.rotated(Vector3.UP,i*PI/2)
		for j in [-1,1]:
			box(j*0.28,0.444,0.035,0.32,0.032,0.042,HEDGE)
			for k in 4:
				box(j*(0.16+0.07*k),0.444,0.077,0.028,0.027,0.022,0xe37955 if k%2 else 0xffcf45)
		painting=saved
	tree(-0.384,0.32,0.31,0)
	tree(0.386,-0.31,0.38,1)

func block(x:float,z:float,y:float,w:float,l:float,floors:int,step:float,wall:int,balcony:=false):
	var save:=painting
	painting=save*Transform3D(Basis.IDENTITY,Vector3(x,y,z))
	box(0,0,0,w,l,floors*step,wall)
	for f in floors:
		var base:=f*step
		box(0,0,base,w+0.014,l+0.014,step*0.085,STONE)
		for i in 4:
			painting=save*Transform3D(Basis(Vector3.UP,i*PI/2),Vector3(x,y,z))
			var width:=w if i%2==0 else l
			var front:float=(l if i%2==0 else w)*0.5
			var count:=clampi(roundi(width/step),2,5)
			for j in count:
				var cx:=width*((j+0.5)/count-0.5)
				var size:=width/count*0.50
				box(cx,front,base+step*0.22,size,0.012,step*0.55,WINDOW)
				box(cx,front+0.005,base+step*0.19,size+0.015,0.02,step*0.065,IVORY)
				if floors<=4:
					box(cx,front+0.008,base+step*0.22,0.008,0.008,step*0.55,STONE)
					box(cx,front+0.008,base+step*0.63,size,0.008,0.008,STONE)
			if balcony and f>0 and i%2==0:
				box(0,front+0.023,base+0.005,w,0.079,0.018,IVORY)
				box(0,front+0.055,base+0.049,w,0.012,0.022,HEDGE)
				box(0,front+0.063,base+0.02,w,0.008,0.028,OAK)
			if f==0:
				box(0,front+0.014,0,0.095,0.025,step*0.77,OAK)
				box(0,front+0.03,0.008,0.13,0.06,0.018,STONE)
				box(0,front+0.02,step*0.78,0.13,0.046,0.014,IVORY)
		painting=save*Transform3D(Basis.IDENTITY,Vector3(x,y,z))
	box(0,0,floors*step,w+0.032,l+0.032,0.023,IVORY)
	painting=save

func tower(x:float,z:float,clock:bool):
	var h:=0.87 if clock else 0.56
	box(x,z,0.03,0.19,0.19,h,STONE)
	for t in [0.09,h-0.18,h]:
		box(x,z,t,0.213,0.213,0.033,IVORY)
	for i in 4:
		var saved:=painting
		painting=saved*Transform3D(Basis(Vector3.UP,i*PI/2),Vector3(x,0,z))
		for j in [-1,1]:
			box(j*0.04,0.097,h-0.34,0.033,0.012,0.13,WINDOW)
		if clock:
			painting=painting*Transform3D(Basis(Vector3.RIGHT,PI/2),Vector3(0,h-0.078,0.097))
			round_part(0,0,0,0.063,0.063,0.012,OAK,12)
			round_part(0,0,0.012,0.053,0.053,0.006,IVORY,12)
			box(0,-0.016,0.02,0.008,0.034,0.005,SLATE)
			box(0.013,0,0.02,0.03,0.008,0.005,SLATE)
		painting=saved
	roof(x,z,h+0.04,0.22,0.22,0.24,SLATE,0)
	round_part(x,z,h+0.28,0.012,0,0.058,GOLD)

# Cross-domed stone church. The four arms meet under a faceted drum with
# recessed lancets. The sanctuary has a polygonal apse opposite the porch.
func georgian_church():
	const ASHLAR:=0xd6b48e
	const TRIM:=0xad805b
	const TILE:=0x71443b
	box(0,0,0.04,0.72,0.60,0.049,TRIM)
	round_part(0,-0.26,0.065,0.162,0.162,0.297,ASHLAR,10)
	round_part(0,-0.26,0.361,0.184,0.01,0.124,TILE,10)
	for i in 4:
		painting=Transform3D(Basis(Vector3.UP,i*PI/2),Vector3.ZERO)
		var end:=0.318 if i%2 else 0.34
		box(0,end/2,0.08,0.321,end,0.33,ASHLAR)
		box(0,end/2,0.387,0.34,end+0.02,0.022,TRIM)
		# Gables stand above the lower aisle roofs.
		var a:=Vector3(-0.161,0.408,end)
		var b:=Vector3(0.161,0.408,end)
		var apex:=Vector3(0,0.563,end)
		face(a,b,apex,apex,ASHLAR)
		if i==0:
			box(0,end,0.098,0.148,0.076,0.182,TRIM)
			box(0,end+0.041,0.098,0.105,0.01,0.153,OAK)
			roof(0,end+0.01,0.284,0.20,0.129,0.066,TILE,0.65)
			for j in [-1,1]:
				box(j*0.118,end+0.006,0.167,0.038,0.014,0.12,TRIM)
				box(j*0.118,end+0.015,0.18,0.021,0.006,0.097,WINDOW)
		elif i!=2:
			for j in [-1,0,1]:
				box(j*0.078,end,0.167,0.047,0.018,0.154,TRIM)
				box(j*0.078,end+0.011,0.184,0.024,0.007,0.13,WINDOW)
		box(0,end+0.004,0.354,0.022,0.016,0.114,TRIM)
		box(0,end+0.005,0.413,0.085,0.016,0.018,TRIM)
		box(0.213,0.218,0.085,0.11,0.126,0.208,ASHLAR)
		roof(0.213,0.218,0.293,0.141,0.16,0.084,TILE)
		painting=painting*Transform3D(Basis(Vector3.UP,PI/2),Vector3(0,0,end/2))
		roof(0,0,0.416,end+0.039,0.364,0.169,TILE,1.0)
	painting=Transform3D.IDENTITY
	round_part(0,0,0.444,0.182,0.182,0.137,TRIM,12)
	round_part(0,0,0.58,0.16,0.16,0.244,ASHLAR,12)
	for i in 12:
		painting=Transform3D(Basis(Vector3.UP,(i+0.5)*TAU/12),Vector3.ZERO)
		box(0,0.156,0.605,0.048,0.013,0.18,TRIM)
		box(0,0.165,0.62,0.026,0.008,0.15,WINDOW)
		rod(Vector3(-0.042,0.814,0.159),Vector3(0,1.062,0),0.008,TRIM)
	painting=Transform3D.IDENTITY
	round_part(0,0,0.8,0.17,0.176,0.024,TRIM,12)
	round_part(0,0,0.824,0.201,0.01,0.245,TILE,12)
	box(0,0,1.052,0.015,0.015,0.131,GOLD)
	box(0,0,1.124,0.09,0.015,0.015,GOLD)

func workshop(id:int):
	if id==29:
		# Bottle kiln, open firebox, amphorae and a glazed ware drying bench.
		shed(-0.223,-0.152,0.035,0.385,0.48,0.248,STONE,TERRACOTTA)
		round_part(0.21,-0.135,0.034,0.195,0.18,0.223,0xb16c50,14)
		round_part(0.21,-0.135,0.257,0.185,0.071,0.203,0xb16c50,14)
		round_part(0.21,-0.135,0.46,0.077,0.081,0.051,TERRACOTTA,14)
		round_part(0.21,-0.135,0.511,0.053,0.053,0.004,0x302628)
		for h in [0.101,0.207]:round_part(0.21,-0.135,h,0.20,0.20,0.014,0x523e31,14)
		box(0.21,0.052,0.037,0.119,0.036,0.119,0x402c28)
		box(0.21,0.073,0.043,0.076,0.009,0.064,0xff735d)
		box(-0.21,0.255,0.035,0.42,0.213,0.067,OAK)
		for j in 8:
			var x:float=-0.367+(j%4)*0.103+(0.54 if j>=4 else 0.0)
			var y:=0.102 if j<4 else 0.035
			var clay:int=[COPPER,IVORY,TERRACOTTA,0x4a7893][j%4] if j<4 else TERRACOTTA
			var r:float=0.04 if j<4 else 0.062
			var z:=0.25 if j<4 else 0.27+(j%2)*0.103
			if j>=4:x-=0.11
			round_part(x,z,y,r*0.55,r,r*1.25,clay)
			round_part(x,z,y+r*1.25,r,r*0.43,r*0.8,clay)
			round_part(x,z,y+r*2.05,r*0.43,r*0.53,r*0.48,clay)
	else:
		# Blacksmith's open-sided forge, chimney, anvil, water and stock bars.
		shed(-0.19,-0.175,0.035,0.451,0.406,0.232,0x92583b,SLATE)
		for x in [-0.39,0.018]:box(x,0.31,0.035,0.031,0.031,0.23,OAK)
		roof(-0.185,0.18,0.264,0.516,0.371,0.097,SLATE,0.98)
		box(0.249,-0.121,0.036,0.254,0.305,0.25,0xb16a4c)
		roof(0.249,-0.121,0.286,0.30,0.35,0.128,0x454548,0.48)
		box(0.25,-0.126,0.356,0.115,0.129,0.29,0xb16a4c)
		box(0.25,-0.126,0.628,0.144,0.154,0.035,SLATE)
		box(0.25,0.039,0.066,0.177,0.027,0.142,0x32282c)
		box(0.25,0.055,0.08,0.132,0.016,0.08,0xff735d)
		box(0.25,0.063,0.08,0.079,0.017,0.048,0xffdc86)
		round_part(0.134,0.266,0.036,0.079,0.07,0.087,OAK)
		for j in 3:box(0.134,0.266,0.123+0.029*j,[0.13,0.069,0.199][j],0.082,0.03,0x343942)
		round_part(0.351,0.307,0.034,0.078,0.092,0.103,OAK)
		round_part(0.351,0.307,0.137,0.077,0.077,0.006,0x3c66a5)
		for j in 5:box(-0.21,0.09+0.037*j,0.046,0.269,0.027,0.032,0x414954)

func mine(id:int):
	var ore:int={8:0x39383e,15:0xa95439,97:0xdaac45}[id]
	# Terraces rise outwards from a dark pit floor. Do not stack solid
	# platforms across the centre, which produced a stepped pyramid.
	for ring in 4:
		var r:=0.086+ring*0.059
		var y:=0.034+ring*0.022
		for i in 12:
			var a:=i*TAU/12
			var b:=(i+1)*TAU/12
			var v:=Vector3(cos(a),0,sin(a))
			var w:=Vector3(cos(b),0,sin(b))
			var center:=Vector3(0.136,y,0.107)
			var c:int=[0x564337,0x806353,0x987760,0xbf9974][ring]
			face(center+v*r,center+w*r,center+w*r+Vector3.UP*0.022,center+v*r+Vector3.UP*0.022,c)
			center.y+=0.022
			face(center+v*r,center+w*r,center+w*(r+0.06),center+v*(r+0.06),c)
			if ring==3:face(center+v*0.326,center+w*0.326,center+w*0.326-Vector3.UP*0.09,center+v*0.326-Vector3.UP*0.09,c)
	round_part(0.136,0.107,0.034,0.087,0.087,0.003,0x392e26,12)
	shed(-0.257,-0.30,0.035,0.342,0.272,0.159,STONE,SLATE)
	var height:=0.50 if id==15 else (0.66 if id==8 else 0.387)
	for t in [-1,1]:
		var top:=Vector3(-0.258,height,0.078+t*0.073)
		for edge in [-1,1]:rod(Vector3(-0.276+edge*0.119,0.034,0.078+t*0.096),top,0.027,0x474849)
		rod(top,Vector3(0.171,0.169,0.11+t*0.039),0.015,0x474849)
		box(-0.258,0.078+t*0.084,height-0.034,0.161,0.017,0.038,GOLD)
	box(-0.258,0.078,height,0.181,0.222,0.04,ore)
	box(-0.258,0.078,height+0.04,0.122,0.152,0.073,IVORY)
	box(-0.258,0.078,height+0.113,0.159,0.193,0.02,SLATE)
	for i in 6:
		round_part(-0.371+(i%3)*0.096,0.32+floori(i/3.0)*0.079,0.035,0.068,0.023,0.08+(i%3)*0.03,ore,6)
	for i in 2:
		var x:float=0.084+i*0.211
		box(x,-0.321,0.037,0.177,0.132,0.051,0x383536)
		box(x+0.05,-0.32,0.088,0.065,0.121,0.074,GOLD)
		box(x+0.05,-0.32,0.13,0.067,0.124,0.021,GLASS)
		box(x-0.036,-0.32,0.088,0.109,0.14,0.047,GOLD)
		round_part(x-0.036,-0.32,0.135,0.059,0.018,0.036,ore)

func landmark(id:int):
	plot()
	for i in 4: box(0,0.42-i*0.033,0.04+i*0.017,0.32,0.045,0.018,IVORY)
	if id==62:
		georgian_church()
	elif id==107:
		block(0,0,0.04,0.66,0.49,2,0.18,STONE)
		roof(0,0,0.42,0.72,0.54,0.25,SLATE,0.82)
		tower(0.24,0.19,true)
		tower(-0.255,0.19,false)
		box(-0.04,0.27,0.07,0.16,0.05,0.26,OAK)
		roof(-0.04,0.29,0.34,0.23,0.12,0.13,SLATE,0)
	elif id in [108,207]:
		for side in [-1,1]:
			block(0.29*side,0,0.04,0.24,0.61,2,0.15,IVORY)
			box(0.29*side,0,0.36,0.22,0.58,0.02,HEDGE)
		round_part(0,0,0.04,0.24,0.24,0.455,0x467582,24)
		for i in 18:
			round_part(0.244*cos(i*TAU/18),0.244*sin(i*TAU/18),0.04,0.009,0.009,0.46,STONE,5)
		for i in 4:
			round_part(0,0,0.49+i*0.045,0.25-i*i*0.014,0.25-(i+1)*(i+1)*0.014,0.045,0x72a3b2,24)
			round_part(0,0,0.49+i*0.045,0.255-i*i*0.014,0.255-i*i*0.014,0.008,IVORY,24)
		round_part(0,0,0.67,0.04,0,0.025,GOLD)
	else:
		block(0,-0.045,0.046,0.67,0.51,2,0.171,STONE)
		for i in 6:
			var x:float=(i-2.5)*0.102
			round_part(x,0.29,0.06,0.028,0.023,0.335,IVORY)
			box(x,0.29,0.37,0.067,0.063,0.036,IVORY)
		box(0,0.245,0.4,0.66,0.21,0.04,IVORY)
		roof(0,0.245,0.44,0.67,0.23,0.12,SLATE,0)
		if id==110:
			for j in 3:box(0,-0.056,0.406+j*0.066,0.662-j*0.139,0.471-j*0.101,0.067,COPPER)
			for x in [-0.36,0.36]:box(x,-0.054,0.045,0.108,0.533,0.443,STONE)
			return
		round_part(0,-0.056,0.41,0.216,0.216,0.16,IVORY,16)
		round_part(0,-0.056,0.57,0.235,0.165,0.119,SLATE,16)
		round_part(0,-0.056,0.689,0.165,0,0.073,SLATE,16)
		round_part(0,-0.056,0.76,0.018,0,0.09,GOLD)

# The six original residential assets have a small building frontage and
# generous working gardens. Keep the footprint and relative building height.
func allotments():
	box(0,0,0,0.99,0.99,0.015,0x577139)
	for k in 4:
		var keep:=painting
		painting=painting.rotated(Vector3.UP,k*PI/2)
		for j in 10:
			shrub(-0.44+j*0.096,0.46,0.018,0.027,0x456127 if j%2 else 0x70883d)
		painting=keep
	for x in [-0.24,0.14]:
		for z in [-0.31,-0.065]:
			box(x,z,0.016,0.30,0.19,0.008,0x6a4831)
			for n in 5:
				box(x-0.12+n*0.06,z,0.025,0.029,0.174,0.009,0x9a7245)
				for m in 4:
					shrub(x-0.12+n*0.06,z-0.065+m*0.043,0.031,0.013,[0x57742c,0x849b3e,0x354d2a][(m+n)%3])
		box(x,-0.19,0.026,0.335,0.028,0.006,PATH)
	box(-0.055,0.0,0.026,0.035,0.85,0.007,PATH)
	box(0,0.10,0.026,0.88,0.044,0.007,PATH)
	for i in 9:
		shrub(0.42,-0.4+i*0.09,0.02,0.018,0x5e7336)
		box(0.42,-0.4+i*0.09,0.05,0.013,0.013,0.012,[0xb99c3a,0x783c7c,0xf4d7b7][i%3])
	for i in [-1,1]:
		box(0.26*i,-0.19,0.033,0.15,0.044,0.022,OAK)
		for j in [-1,1]: box(0.26*i+j*0.05,-0.19,0.018,0.013,0.036,0.016,OAK)

func cottage(x:float,z:float,w:float,l:float,timber:bool,wall:int):
	block(x,z,0.022,w,l,1,0.114,wall)
	roof(x,z,0.143,w+0.033,l+0.03,0.092,SLATE,0.86)
	box(x+w*0.23,z-l*0.18,0.19,0.035,0.035,0.083,0x98654b)
	if timber:
		for side in [-1,1]:
			for j in [-1,0,1]:
				box(x+j*w*0.43,z+l*0.5*side,0.026,0.016,0.012,0.113,OAK)
			box(x,z+side*l*0.5,0.112,w,0.01,0.016,OAK)

func classic_home(id:int):
	allotments()
	if id in [4,36,33]:
		cottage(-0.22,0.27,0.28,0.24,id==36,0xead1aa if id==36 else 0x917e62)
		cottage(0.14,0.29,0.23,0.21,id==36,0xc7b89b)
		box(0.34,0.34,0.025,0.13,0.12,0.065,0x9c835a)
		roof(0.34,0.34,0.09,0.15,0.13,0.046,SLATE)
		box(0.34,0.403,0.043,0.046,0.008,0.033,WINDOW)
	elif id==38:
		for i in [-1,1]:
			block(i*0.19,0.27,0.024,0.29,0.24,1,0.12,0xf0ddbf)
			box(i*0.19,0.27,0.151,0.31,0.26,0.024,0x8c8a81)
			box(i*0.19,0.34,0.174,0.11,0.08,0.013,0x77786f)
	else:
		var floors:=3 if id==40 else 2
		for i in 3:
			var x:float=(i-1)*0.215
			var c:int=0xb16c50 if i!=1 else (0xe2caa4 if id!=37 else 0xbaa282)
			block(x,0.26,0.025,0.213,0.30,floors,0.113,c)
			roof(x,0.26,0.048+floors*0.113,0.222,0.325,0.074,SLATE,0.94)
			box(x+0.07,0.22,0.09+floors*0.113,0.027,0.032,0.072,0xa97155)
			shrub(x,0.432,0.023,0.034,HEDGE)
			if id==39:
				box(x,0.434,0.151,0.171,0.053,0.024,IVORY)
				for side in [-1,1]:box(x+side*0.074,0.444,0.035,0.017,0.018,0.129,OAK)

func housing(id:int):
	if id in [4,33,36,37,38,39,40]:
		classic_home(id)
		return
	plot()
	if id==104:
		for k in 3:
			var w:=0.68-k*0.184
			block(0,0,0.04+k*0.444,w,w,3,0.148,0xe4b981)
			for i in 4:
				var save:=painting
				painting=save.rotated(Vector3.UP,i*PI/2)
				for j in [-1,1]: box(j*w*0.39,w/2,0.04+k*0.444,0.036,0.043,0.5,IVORY)
				painting=save
		round_part(0,0,1.4,0.016,0,0.18,GOLD)
	elif id in [64,65,66,103,37,40]:
		var floors:=4 if id==103 else 6
		block(0,0,0.039,0.609,0.55,floors,0.16,0xb56446 if id==65 else (IVORY if id==64 else 0xf3d398),true)
		box(0,0,0.058+floors*0.16,0.58,0.53,0.033,COPPER)
		if id==64:
			for side in [-1,1]:box(0.317*side,0,0.04,0.064,0.227,1.073,0x39698c)
		if id==66:
			roof(0,0,1.053,0.705,0.631,0.182,0x3f7766)
		box(-0.11,0,0.085+floors*0.16,0.21,0.23,0.085,IVORY)
	elif id in [4,36,38,39]:
		for pt in [Vector2(-0.206,-0.13),Vector2(0.206,-0.13),Vector2(0.204,0.23)]:
			block(pt.x,pt.y,0.04,0.285,0.25,1 if id==4 else 2,0.166,IVORY)
			roof(pt.x,pt.y,0.229 if id==4 else 0.395,0.316,0.29,0.097,TERRACOTTA)
	else:
		var gothic:=id==106
		var h:=0.26 if id==101 else 0.449
		block(0,0,0.04,0.62,0.49,1 if id==101 else 2,0.195,0xa57547 if id==101 else STONE)
		roof(0,0,h,0.69,0.56,0.209,SLATE if gothic or id==101 else TERRACOTTA,0.94 if gothic else 0.46)
		box(0.18,-0.062,h+0.084,0.06,0.07,0.19,0x9b5a3c)
		if gothic:
			for side in [-1,1]:
				box(0,side*0.252,0.224,0.63,0.016,0.025,OAK)
				for i in 5: box((i-2)*0.147,side*0.25,0.227,0.018,0.023,0.22,OAK)
				for i in [-1,1]:
					box(0.166*i,side*0.218,0.41,0.106,0.122,0.118,STONE)
					box(0.166*i,side*0.28,0.448,0.059,0.01,0.069,WINDOW)
					roof(0.166*i,side*0.21,0.53,0.152,0.17,0.081,SLATE,0.1)
			# Pointed stone gables, narrow lancet windows, and finials.
			for side in [-1,1]:
				for x in [-0.235,0.235]:
					box(x,side*0.26,0.05,0.045,0.045,0.38,STONE)
					round_part(x,side*0.26,0.43,0.033,0.0,0.095,SLATE,4)
				for x in [-0.15,0.0,0.15]:
					box(x,side*0.254,0.27,0.056,0.011,0.086,WINDOW)
					# Diamond top creates a pointed lancet silhouette.
					var saved:=painting
					painting=Transform3D(Basis(Vector3.BACK,PI/4),Vector3(x,0.354,side*0.254))
					box(0,0,-0.023,0.04,0.012,0.04,WINDOW)
					painting=saved
			for side in [-1,1]:
				box(side*0.31,0,0.034,0.035,0.33,0.4,STONE)
				round_part(side*0.327,0,0.443,0.06,0.0,0.19,SLATE,4)
				box(side*0.327,0,0.628,0.012,0.012,0.045,GOLD)
		if id==102:
			for i in [-1,1]: round_part(i*0.096,0.316,0.043,0.016,0.016,0.223,IVORY)
			box(0,0.3,0.26,0.27,0.15,0.03,IVORY)

# Bridge tiles share the simulation topology but use a raised, supported deck.
const BRIDGE_RISE:=0.28

func approach_height(p:Vector3,mask:int)->float:
	var h:=0.0
	var values:=[p.x,p.z,-p.x,-p.z]
	for i in 4:
		if mask&(1<<i):h=maxf(h,clampf(values[i]+0.5,0.0,1.0)*BRIDGE_RISE)
	return h

func bridge_structure(id:int,mask:int):
	var rail:=id==48
	var timber:=id==46
	var edge_color:=OAK if timber else (0x65716f if rail else 0xa49c89)
	# Narrow supports leave a visible water channel under the deck.
	box(0,0,-0.15,0.26,0.26,0.36,OAK if timber else 0x928b7e)
	box(0,0,0.17,0.43,0.43,0.075,edge_color)
	# Structural girders beneath the roadway, aligned with each connected arm.
	for i in 4:
		painting=Transform3D(Basis(Vector3.UP,(1-i)*PI/2),Vector3.ZERO)
		if mask&(1<<i):
			for side in [-1,1]:
				box(side*0.29,0.25,0.205,0.075,0.50,0.075,edge_color)
		else:
			# No guardrail across a connected road or railway end.
			for j in 3:
				box((j-1)*0.35,0.465,0.315,0.044,0.045,0.155,edge_color)
			box(0,0.465,0.443,0.99,0.047,0.035,edge_color)
			if rail or timber:
				box(0,0.465,0.373,0.97,0.028,0.025,edge_color)
			else:
				box(0,0.465,0.315,0.99,0.09,0.074,edge_color)
			if rail:
				rod(Vector3(-0.46,0.34,0.465),Vector3(0,0.64,0.465),0.035,edge_color)
				rod(Vector3(0,0.64,0.465),Vector3(0.46,0.34,0.465),0.035,edge_color)
				box(0,0.465,0.315,0.043,0.043,0.34,edge_color)
	painting=Transform3D.IDENTITY

func transport(id:int,mask:int):
	var bridges:=id in [46,47,48]
	var approach:=(mask>>4)&15 if id in [7,9,11] else 0
	mask&=15
	var start:=verts.size()
	transport_surface(id,mask,approach!=0)
	if bridges or approach:
		for i in range(start,verts.size()):
			var p:=verts[i]
			p.y+=BRIDGE_RISE if bridges else approach_height(p,approach)
			verts[i]=p
		# Recompute sloping road normals; the original transport geometry is quad-based.
		for i in range(start,verts.size(),4):
			var n:Vector3=(verts[i+1]-verts[i]).cross(verts[i+2]-verts[i]).normalized()
			for j in 4:normals[i+j]=n
	if bridges:
		bridge_structure(id,mask)
	elif approach:
		# Stone-faced approach embankment, from ground to its raised deck.
		var a:=Vector3(-0.5,0,-0.5)
		var b:=Vector3(0.5,0,-0.5)
		var c:=Vector3(0.5,0,0.5)
		var d:=Vector3(-0.5,0,0.5)
		for edge in [[a,b],[b,c],[c,d],[d,a]]:
			var u:Vector3=edge[0]
			var v:Vector3=edge[1]
			var hu:=approach_height(u,approach)
			var hv:=approach_height(v,approach)
			if hu>0.001:
				face(v,u,u+Vector3.UP*hu,v+Vector3.UP*hv,0x9d9686)
			elif hv>0.001:
				face(v,u,v+Vector3.UP*hv,v+Vector3.UP*hv,0x9d9686)

func transport_slab(x:float,z:float,y:float,w:float,l:float,h:float,col:int,split:bool):
	# Subdivide approach paving so even a multi-directional ramp follows the
	# same profile as vehicles instead of interpolating four raised corners.
	if not split:
		box(x,z,y,w,l,h,col)
		return
	for i in 4:
		for j in 4:
			box(x+w*((i+0.5)/4.0-0.5),z+l*((j+0.5)/4.0-0.5),y,w/4.0,l/4.0,h,col)

func transport_surface(id:int,mask:int,split:=false):
	var rail:=id in [9,48,60,61]
	var col:=0x6c6156 if rail else (0x66666a if id in [7,46] else 0x52565b)
	transport_slab(0,0,0,1,1,0.035,PATH,split)
	transport_slab(0,0,0.035,0.73,0.73,0.006,col,split)
	if id==61:
		box(0,0,-0.48,0.237,0.237,0.48,STONE)
		box(0,0,-0.098,0.772,0.772,0.108,SLATE)
	elif id==60:
		for t in [-1,1]:box(0.312*t,0,0.043,0.021,0.616,0.015,GOLD)
	elif id in [9,48] and not mask:
		for j in 5:box(0,0.12*j-0.24,0.041,0.58,0.058,0.018,OAK)
		for t in [-1,1]:box(t*0.166,0,0.059,0.033,0.72,0.028,0x9a9c9b)
	elif id in [11,47] and not mask:box(0,0,0.041,0.025,0.19,0.002,IVORY)
	for i in 4:
		if not (mask & (1<<i)): continue
		painting=Transform3D(Basis(Vector3.UP,(1-i)*PI/2),Vector3.ZERO)
		transport_slab(0,0.43,0.041,0.73,0.14,0.004,col,split)
		if rail:
			if id==60:box(0.312,0.25,0.049,0.021,0.5,0.014,GOLD)
			if id==61:box(0,0.414,-0.043,0.772,0.172,0.079,SLATE)
			for j in 4: box(0,0.12*j+0.06,0.045,0.58,0.058,0.018,OAK)
			for t in [-1,1]: box(t*0.166,0.25,0.061,0.033,0.5,0.028,0x9a9c9b)
		elif id in [11,47]:
			box(0,0.34,0.046,0.025,0.19,0.002,0xf6f2e8)
			for t in [-1,1]: box(t*0.343,0.415,0.046,0.019,0.17,0.002,IVORY)
	painting=Transform3D.IDENTITY

# Common details in the source's compact farm and forestry illustrations.
func shed(x:float,z:float,y:float,w:float,l:float,h:float,wall:int,tiles:int):
	box(x,z,y,w,l,h,wall)
	for side in [-1,1]:
		for end in [-1,1]: box(x+w*0.493*end,z+l*0.493*side,y,0.012,0.012,h,OAK)
		for j in 3:
			box(x+(j-1)*w*0.24,z+side*l*0.5,y+0.009,0.006,0.005,h-0.009,0x745231)
		var pane_w:=minf(l*0.26,0.10)
		var pane_h:=h*0.32
		box(x+side*w*0.5,z-l*0.13,y+h*0.42,0.009,pane_w+0.012,pane_h+0.012,OAK)
		box(x+side*(w*0.5+0.007),z-l*0.13,y+h*0.43,0.006,pane_w,pane_h,WINDOW)
		box(x+side*(w*0.5+0.011),z-l*0.13,y+h*0.43,0.004,0.005,pane_h,STONE)
		# Front and rear panes flank the front entrance.
		for j in [-1,1]:
			box(x+j*w*0.29,z+side*(l*0.5+0.006),y+h*0.43,w*0.15,0.008,pane_h,WINDOW)
	box(x,z+l/2+0.003,y,0.057,0.012,h*0.83,0x392c21)
	box(x,z+l/2+0.010,y,0.043,0.005,h*0.78,OAK)
	box(x,z+l/2+0.015,y+0.003,0.066,0.031,0.008,0x928476)
	var prev:=painting
	painting=prev*Transform3D(Basis(Vector3.UP,PI/2),Vector3(x,0,z))
	roof(0,0,y+h+0.006,l+0.04,w+0.036,h*0.54,tiles,1.0)
	box(0,0,y+h*1.54+0.006,l+0.045,0.013,0.009,0x564638)
	for side in [-1,1]:
		for j in range(1,5):
			box(0,(w+0.036)*0.1*side*j,y+h*(1.54-0.108*j)+0.006,l+0.039,0.005,0.004,0x524638)
	painting=prev

func forestry(v:int):
	# Local dimensions are fractions of the 4 by 4 lot.
	box(0,0,0,0.965,0.966,0.006,0x577139)
	round_part(0.14,0.038,0.006,0.341,0.343,0.004,0x9f8a62,13)
	shed(0.035,-0.103,0.011,0.164,0.235,0.112,[0x84664b,0xd2b07e,0xbab29a][v],[SLATE,TERRACOTTA,0x767735][v])
	for i in 6:
		var x:float=-0.35+(i%2)*0.125
		var z:float=-0.31+floorf(i*0.5)*0.257+0.053*(i%2)
		var h:float=0.255+0.039*((v+i)%3)
		wind_root=painting*Vector3(x,0,z)
		wind_height=h
		round_part(x,z,0,0.017,0.009,h*0.81,OAK,6)
		for j in 4:
			round_part(x,z,h*(0.23+j*0.14),0.104-j*0.016,0.004,h*0.35,[0x334631,0x42593a,0x577049,0x66774b][j],9)
	wind_height=0.0
	if v!=0: tree(-0.24,0.326,0.309,0)
	for i in 3:
		var x:float=0.251+0.072*i
		round_part(x,-0.364,0.005,0.03,0.026,0.035,OAK,8)
		round_part(x,-0.364,0.04,0.026,0.025,0.003,STONE,8)
	# Roundwood with sawn ends, a firewood cage and a charcoal kiln.
	for i in 2:
		for j in 3:
			for k in 3-j:
				var x:float=(-0.411 if i==0 else 0.138)+(k+j*0.5)*0.037
				var z:float=0.276 if i==0 else 0.283
				var length:float=0.243 if i==0 else 0.107
				painting=Transform3D(Basis(Vector3.RIGHT,PI/2),Vector3(x,0.027+j*0.031,z-length*0.5))
				round_part(0,0,0,0.019,0.018,length,0x64482f,7)
				round_part(0,0,length,0.015,0.015,0.002,0xd3a66a,7)
	painting=Transform3D.IDENTITY
	for i in [-1,1]:
		for j in [-1,1]:box(0.175+i*0.061,0.283+j*0.055,0.005,0.009,0.01,0.104,OAK)
		box(0.175+i*0.061,0.283,0.087,0.009,0.12,0.009,OAK)
	round_part(0.313,-0.045,0.01,0.095,0.039,0.078,0x38352e,11)
	round_part(0.313,-0.045,0.088,0.04,0.021,0.011,0x484139,9)
	for j in 7:
		painting=Transform3D(Basis(Vector3.UP,j*TAU/7)*Basis(Vector3.RIGHT,-0.61),Vector3(0.313,0.009,-0.045)+Vector3.BACK.rotated(Vector3.UP,j*TAU/7)*0.096)
		box(0,0,0,0.008,0.008,0.084,0x835b3b)
	painting=Transform3D.IDENTITY
	for j in 27:
		var a:=j*2.39996
		var r:=0.402+0.042*cos(j*0.94)
		shrub(cos(a)*r,sin(a)*r,0.007,0.014+0.007*(j%3),[0x606a3c,0x93904a,0x87856a][j%3])

func farm(v:int):
	box(0,0,0,0.962,0.968,0.01,0x577139)
	box(0,0.145,0.011,0.789,0.539,0.006,0x6c5038)
	box(0,-0.17,0.011,0.756,0.09,0.004,PATH)
	for i in 9:
		var x:float=(i-4)*0.084
		box(x,0.145,0.017,0.058,0.523,0.009,0x846346)
		for j in 9:
			var z:=j*0.055-0.078
			wind_root=painting*Vector3(x,0.026,z)
			wind_height=0.028+v*0.025
			round_part(x,z,0.026,0.023,0.012,0.016+v*0.013,[0x757e44,0x516639,0x8b984f][(i+j)%3],5)
			if v>0: round_part(x,z,0.04+v*0.012,0.016,0.01,0.012,0xcdd1a5 if v==2 else 0x839465,5)
			wind_height=0.0
	for i in [-1,1]:
		for j in 9: box((j-4)*0.101,0.145+i*0.274,0.012,0.011,0.011,0.055,OAK)
		for j in 5: box(i*0.404,0.145+(j-2)*0.091,0.012,0.011,0.011,0.055,OAK)
		for j in 2:
			box(0,0.145+i*0.274,0.026+j*0.024,0.81,0.006,0.009,0xa48b66)
			box(i*0.404,0.145,0.026+j*0.024,0.006,0.55,0.009,0xa48b66)
	shed(-0.205,-0.284,0.011,0.178,0.196,0.113,0x9e5040,SLATE)
	shed(0.172,-0.28,0.011,0.15,0.16,0.083,0x85654a,0x906955)

# Two distinct waterfront lots, inspired by the source's harbour and fishing
# art. The bridge supplies the real adjacent navigable-water direction.
func waterfront(id:int,side:int):
	var saved:=painting
	painting=Transform3D(Basis(Vector3.UP,(1-side)*PI*0.5),Vector3.ZERO)
	box(0,0,0,0.97,0.97,0.023,0x577139)
	box(0,0.29,0.015,0.97,0.42,0.05,STONE)
	for i in 8:
		box(-0.44+i*0.125,0.495,0.025,0.12,0.055,0.045,0xc4af8a)
		if i%2==0: round_part(-0.44+i*0.125,0.46,0.062,0.024,0.025,0.061,OAK,8)
	if id==79:
		shed(0.05,-0.11,0.03,0.53,0.50,0.34,0xb19770,COPPER)
		roof(0.05,-0.11,0.37,0.58,0.55,0.19,COPPER,0.70)
		box(0.17,-0.21,0.43,0.085,0.075,0.19,0x9e684d)
		box(0.05,0.147,0.07,0.19,0.03,0.235,OAK)
		for x in [-0.35,-0.09]:
			box(x,0.15,0.06,0.023,0.026,0.25,OAK)
		roof(-0.22,0.12,0.31,0.34,0.30,0.056,COPPER)
		for j in 5:
			box(-0.33+j*0.051,0.16,0.14,0.012,0.025,0.11,0x9c835a)
	else:
		block(0,-0.09,0.025,0.66,0.47,2,0.15,0xb0634b)
		roof(0,-0.09,0.35,0.73,0.55,0.17,COPPER,0.94)
		box(0,0.157,0.034,0.21,0.025,0.22,OAK)
		for side_col in [-1,1]:
			box(side_col*0.34,0.143,0.03,0.025,0.033,0.32,IVORY)
			box(side_col*0.18,0.143,0.03,0.025,0.033,0.32,IVORY)
		# Quayside crane with articulated boom and hanging cargo.
		box(-0.36,0.24,0.065,0.13,0.13,0.052,STONE)
		box(-0.36,0.24,0.116,0.032,0.038,0.32,0x53675b)
		var crane:=painting
		painting=crane*Transform3D(Basis(Vector3.BACK,-0.78),Vector3(-0.36,0.43,0.24))
		box(0,0,0,0.031,0.031,0.28,0x526f60)
		painting=crane
		box(-0.17,0.24,0.28,0.008,0.008,0.25,OAK)
		box(-0.17,0.24,0.24,0.09,0.09,0.065,0xc69354)
	for j in 6:
		var x:float=0.15+(j%3)*0.080
		var z:float=0.24+floori(j/3.0)*0.08
		if j%2==0: round_part(x,z,0.065,0.031,0.035,0.073,0xa07843,8)
		else:
			box(x,z,0.065,0.065,0.065,0.07,0xd4a360)
			box(x,z,0.135,0.065,0.014,0.006,OAK)
	painting=saved

# Industrial silhouettes are built around each site's production equipment.
func industry(id:int):
	if id in [94,95,96]:
		shed(-0.216,-0.137,0.035,0.416,0.538,0.225,IVORY,TERRACOTTA)
		for i in 3:
			var x:float=0.075+i*0.145
			if id==94:
				for j in 5:shrub(x,-0.33+j*0.108,0.098,0.076,HEDGE)
				for j in [-0.36,0.16]:box(x,j,0.033,0.02,0.02,0.16,OAK)
			elif id==95:
				round_part(x,-0.18,0.034,0.07,0.07,0.335,0x92b3ac,12)
				round_part(x,-0.18,0.369,0.07,0.015,0.06,IVORY)
			else:
				round_part(x,-0.1,0.034,0.073,0.064,0.178,0xb96d39)
				round_part(x,-0.1,0.212,0.066,0.018,0.17,0xdf9843)
				rod(Vector3(x,0.376,-0.1),Vector3(x,0.317,0.08),0.027,0xdf9843)
				round_part(x,0.08,0.035,0.055,0.033,0.284,0xb96d39)
		for j in 5:
			var x:=j*0.177-0.35
			round_part(x,0.294,0.035,0.07,0.07,0.145,OAK)
			for y in [0.062,0.149]:round_part(x,0.294,y,0.074,0.074,0.014,SLATE)
	elif id in [74,99,84,10,18]:
		block(0,-0.29,0.034,0.76,0.25,1,0.205,0xb16c50 if id in [10,18] else IVORY)
		box(0,-0.29,0.259,0.8,0.29,0.032,SLATE)
		if id==74:
			for x in [-0.22,0.22]:
				round_part(x,0.133,0.035,0.197,0.117,0.37,0xb3b3a8,16)
				round_part(x,0.133,0.405,0.117,0.139,0.142,IVORY,16)
				round_part(x,0.133,0.547,0.106,0.107,0.003,SLATE,16)
		elif id==99:
			for j in 3:
				var x:=j*0.26-0.26
				round_part(x,0.277,0.034,0.122,0.122,0.188,0xbfc6c3,12)
				round_part(x,0.277,0.222,0.122,0.032,0.048,SLATE,12)
				round_part(x,0,0.034,0.063,0.063,0.45+j*0.09,0x8d9ca0)
				for k in 4:round_part(x,0,0.11+k*0.108,0.078,0.078,0.018,GOLD)
				rod(Vector3(x,0.34,0),Vector3(x,0.23,0.277),0.025,GOLD)
		else:
			for i in (2 if id==10 else 1):
				for k in 6:round_part(-0.30+i*0.18,-0.29,0.291+k*0.083,0.063-k*0.004,0.059-k*0.004,0.083,IVORY if k%2 else TERRACOTTA)
			if id==18:
				for x in [-0.21,0.21]:
					round_part(x,0.123,0.034,0.135,0.183,0.29,0x704237)
					round_part(x,0.123,0.324,0.183,0.092,0.19,SLATE)
					round_part(x,0.123,0.514,0.094,0.094,0.089,0x464a53)
					box(x,0.269,0.075,0.106,0.052,0.092,0xff735d)
				box(0,0.38,0.036,0.78,0.065,0.019,0xffdc86)
			elif id==84:
				shed(0.16,0.044,0.034,0.483,0.32,0.23,COPPER,SLATE)
				for i in 4:box(-0.32+i*0.215,0.347,0.034,0.191,0.16,0.115,[HEDGE,GOLD,SLATE,COPPER][i])
			else:
				for i in 6:
					round_part(-0.25+i%3*0.24,0.016+floori(i/3.0)*0.228,0.035,0.148,0.025,0.14+(i%2)*0.06,0x373539)
				rod(Vector3(0.34,0.12,0.37),Vector3(0.34,0.346,-0.25),0.085,0x817d70)
	elif id==81:
		shed(-0.183,-0.18,0.034,0.443,0.412,0.225,OAK,0x767735)
		for x in [0.137,0.244,0.351]:
			for j in 3:box(x,-0.13,0.034+j*0.042,0.097,0.51,0.033,0xd59451)
		for i in 4:rod(Vector3(-0.406,0.083,0.18+i*0.076),Vector3(0,0.083,0.18+i*0.076),0.067,OAK)
		box(0.228,0.299,0.035,0.335,0.113,0.08,SLATE)
	elif id in [51,71,87]:
		var bays:=3 if id==71 else (2 if id==51 else 1)
		for i in bays:
			var x:float=(i-(bays-1)*0.5)*0.287
			shed(x,-0.111,0.035,0.254,0.55,0.21,0xc3986a if id==51 else IVORY,COPPER if id==87 else SLATE)
			box(x,0.192,0.036,0.18,0.029,0.162,0x4e5a60)
			for j in 4:box(x,0.209,0.061+j*0.034,0.17,0.006,0.008,0x758385)
		for i in bays+1:box(-0.36+i*0.191,0.31,0.033,0.154,0.111,0.094,0xb17c43)
		if id==87:
			box(0.307,0.06,0.076,0.161,0.292,0.126,IVORY)
			box(0.307,0.227,0.064,0.164,0.117,0.10,COPPER)
	else:
		var count:=3 if id in [12,28] else 2
		for i in count:
			var z:float=-0.327+i*0.204
			box(0,z,0.035,0.753,0.202,0.211,0xb16a4c if id==12 else IVORY)
			roof(0,z,0.246,0.801,0.218,0.069,COPPER if id==72 else SLATE,1.0)
			for side in [-1,1]:box(0.379*side,z,0.064,0.016,0.119,0.121,WINDOW)
		if id==12:
			round_part(-0.30,-0.327,0.30,0.061,0.04,0.278,0xb16c50)
			box(0,0.29,0.042,0.59,0.123,0.11,OAK)
		elif id==28:
			for j in 5:round_part(-0.347+j*0.118,0.304,0.035,0.052,0.052,0.164,[IVORY,COPPER,TERRACOTTA][j%3])
		elif id==72:
			for j in 4:
				box(-0.285+j*0.19,0.19,0.036,0.173,0.42,0.137,0x5c818d)
				for i in 6:box(-0.285+j*0.19,0.042+i*0.054,0.173,0.137,0.022,0.012,GLASS)
		else:
			for j in 4:
				var x:=j*0.206-0.31
				box(x,0.228,0.063,0.132,0.247,0.058,[TERRACOTTA,IVORY,COPPER,SLATE][j])
				box(x,0.215,0.121,0.119,0.122,0.046,GLASS)
				for k in [-1,1]:box(x+k*0.059,0.228,0.037,0.025,0.19,0.041,0x34383b)


func monument(stage:int):
	# Five building phases followed by the finished gilt cap.
	for i in mini(3,stage+1):
		box(0,0,0.034+0.072*i,0.68-0.12*i,0.68-0.12*i,0.072,STONE)
		box(0,0,0.093+0.072*i,0.69-0.12*i,0.69-0.12*i,0.014,IVORY)
	for i in maxi(0,mini(stage-1,3)*3):
		var r:=0.169-i*0.007
		round_part(0,0,0.25+i*0.078,r,r-0.007,0.078,IVORY if i%3 else 0xd6c9ae)
	if stage==5:
		round_part(0,0,0.952,0.112,0,0.218,GOLD)
		box(0,0.148,0.274,0.104,0.018,0.11,0x82572a)
		return
	var levels:=stage+1
	for x in [-0.236,0.236]:
		for z in [-0.236,0.236]:
			box(x,z,0.034,0.021,0.021,0.27+levels*0.174,OAK)
		for j in levels:
			var h:=0.25+0.174*j
			box(x,0,h,0.102,0.54,0.021,0xc38c57)
			rod(Vector3(x,h,-0.235),Vector3(x,h+0.174,0.235),0.013,OAK)
		box(0,x,0.25+0.174*(levels-1),0.48,0.066,0.019,OAK)
	for j in 3:box(-0.245,0.397,0.035+j*0.051,0.185-j*0.021,0.114,0.05,STONE)
	box(0.356,0.37,0.034,0.034,0.037,1.203,SLATE)
	rod(Vector3(0.356,0.93,0.37),Vector3(0.155,1.216,0.37),0.027,GOLD)
	box(0.243,0.37,1.205,0.465,0.053,0.042,GOLD)
	box(0.432,0.37,1.13,0.08,0.082,0.079,SLATE)

func launch_pad(stage:int):
	round_part(0,0,0.034,0.38,0.322,0.069,SLATE,12)
	for x in [-0.36,-0.23]:box(x,-0.117,0.04,0.034,0.044,0.91,TERRACOTTA)
	for j in 6:
		box(-0.3,-0.117,0.162+j*0.155,0.2,0.18,0.022,IVORY)
		rod(Vector3(-0.36,0.035+j*0.155,-0.117),Vector3(-0.23,0.162+j*0.155,-0.117),0.019,TERRACOTTA)
	if stage>=3:return
	round_part(0,0,0.103,0.11,0.11,0.32 if stage==0 else 0.745,IVORY,12)
	for x in [-0.146,0.146]:
		round_part(x,0,0.103,0.051,0.051,0.37,0xc16c35)
		round_part(x,0,0.473,0.051,0,0.12,STONE)
	if stage>0:
		round_part(0,0,0.848,0.11,0,0.216,TERRACOTTA,12)
		round_part(0,0,0.68,0.111,0.111,0.058,SLATE)

func district_site(id:int):
	match id:
		52: # connected labs and telescope
			for x in [-0.25,0.25]:
				block(x,0,0.035,0.322,0.627,3,0.123,0xb0d0ca)
				box(x,0,0.42,0.349,0.648,0.039,SLATE)
			box(0,0.05,0.23,0.218,0.13,0.112,WINDOW)
			round_part(-0.25,-0.15,0.459,0.139,0.092,0.088,IVORY,12)
			round_part(-0.25,-0.15,0.547,0.092,0.002,0.04,IVORY,12)
			rod(Vector3(-0.25,0.55,-0.15),Vector3(-0.16,0.693,-0.093),0.048,SLATE)
		57: # passenger hall and train shed
			block(-0.14,-0.18,0.034,0.537,0.393,2,0.166,0xb46c54)
			roof(-0.14,-0.18,0.39,0.58,0.426,0.127,SLATE,0.96)
			tower(0.222,-0.17,true)
			for x in [-0.39,-0.13,0.13,0.39]:
				for z in [0.081,0.35]:box(x,z,0.033,0.024,0.022,0.196,SLATE)
			roof(0,0.21,0.218,0.928,0.35,0.107,COPPER,1)
		58: # subway stairwell
			box(0,0,0.035,0.58,0.789,0.021,0x243136)
			for j in 8:box(0,0.359-j*0.082,0.056,0.5,0.081,0.011+j*0.011,STONE)
			for x in [-0.314,0.314]:
				box(x,0,0.034,0.055,0.812,0.143,SLATE)
				for z in [-0.346,0.163]:box(x,z,0.177,0.033,0.037,0.223,COPPER)
			roof(0,-0.079,0.4,0.763,0.672,0.112,0x388f8f)
			box(0,0.266,0.325,0.225,0.025,0.119,0x2563a5)
			for i in [-1,1]:
				box(i*0.063,0.283,0.343,0.017,0.01,0.081,IVORY)
				rod(Vector3(i*0.063,0.422,0.283),Vector3(0,0.365,0.283),0.018,IVORY)
		59:
			for x in [-0.31,0.31]:box(x,0,0.033,0.104,0.416,0.435,STONE)
			box(0,0,0.468,0.97,0.554,0.069,SLATE)
			for z in [-0.232,0.232]:
				for x in [-0.351,0,0.351]:box(x,z,0.537,0.017,0.021,0.231,IVORY)
			roof(0,0,0.768,0.98,0.62,0.109,COPPER,1)
			for i in 12:box(-0.38+0.064*i,0.363,0.035,0.064,0.159,0.042*(i+1),STONE)
		83:
			for j in 3:
				var z:=j*0.278-0.278
				box(0,z,0.034,0.83,0.209,0.238,0x92a497)
				for i in 9:box(-0.354+i*0.089,z+0.11,0.066,0.064,0.016,0.184,SLATE)
				box(0,z,0.271,0.85,0.225,0.023,COPPER)
				box(0.31,z,0.295,0.146,0.117,0.039,IVORY)
		85:
			for x in [-0.288,0,0.288]:
				box(x,-0.252,0.035,0.055,0.089,0.381,SLATE)
				box(x,-0.099,0.034,0.121,0.089,0.188,0x398869)
				box(x,-0.05,0.13,0.094,0.011,0.055,GLASS)
				for t in [-1,1]:box(x+t*0.12,0.219,0.035,0.016,0.378,0.005,IVORY)
			box(0,-0.19,0.416,0.888,0.417,0.042,0x398869)
			for i in 5:box(i*0.173-0.346,-0.19,0.459,0.165,0.392,0.009,GLASS)
		86:
			block(0,0,0.034,0.79,0.66,2,0.172,0x697985)
			for i in 8:box(-0.35+i*0.10,0.336,0.039,0.037,0.028,0.354,SLATE)
			for x in [-0.255,0,0.255]:
				for z in [-0.146,0.146]:
					box(x,z,0.398,0.223,0.234,0.061,STONE)
					round_part(x,z,0.459,0.092,0.092,0.018,SLATE,12)
					for a in [-1,1]:rod(Vector3(x-0.055,0.48,z+a*0.055),Vector3(x+0.055,0.48,z-a*0.055),0.012,IVORY)
		91:
			for i in 3:
				var x:=i*0.269-0.269
				var h:=0.236 if i!=1 else 0.368
				box(x,-0.033,0.034,0.261,0.636,h,WINDOW)
				roof(x,-0.033,h+0.034,0.289,0.718,0.087,0x6a858f,0.97)
				for t in [-1,1]:box(x+t*0.11,0.296,0.034,0.023,0.027,h,IVORY)
			box(0,0.371,0.219,0.766,0.187,0.037,STONE)
		92:
			block(0,-0.079,0.035,0.726,0.521,2,0.162,0xe6d1ae)
			for i in 4:box(0,0.302,0.033+i*0.021,0.78-0.033*i,0.314-0.045*i,0.021,STONE)
			for i in 8:round_part(i*0.09-0.315,0.298,0.117,0.026,0.021,0.25,IVORY)
			roof(0,0,0.367,0.833,0.787,0.155,TERRACOTTA,0.0)
			round_part(0,-0.08,0.449,0.169,0.128,0.108,COPPER,16)
			round_part(0,-0.08,0.557,0.128,0,0.078,COPPER,16)
		98: # pumpjack bearing and storage tanks
			for x in [-0.252,0.252]:
				round_part(x,-0.269,0.035,0.163,0.163,0.291,IVORY,12)
				round_part(x,-0.269,0.326,0.173,0.026,0.063,SLATE,12)
			for x in [-0.154,0.154]:rod(Vector3(x,0.036,0.16),Vector3(0,0.48,0.16),0.042,SLATE)
			shed(-0.28,0.16,0.034,0.14,0.169,0.114,TERRACOTTA,SLATE)
			box(0.3,0.16,0.034,0.103,0.107,0.047,SLATE)
		100:
			block(0,-0.065,0.036,0.634,0.521,1,0.275,0x543849)
			roof(0,-0.06,0.328,0.68,0.573,0.122,SLATE)
			for x in [-0.192,0.192]:
				box(x,0.21,0.087,0.201,0.054,0.167,GOLD)
				box(x,0.24,0.102,0.176,0.014,0.137,WINDOW)
			box(0,0.269,0.267,0.669,0.171,0.032,GOLD)
			round_part(0,0,0.438,0.005,0.113,0.112,0x42b5c8)
			round_part(0,0,0.55,0.113,0.063,0.054,0xace2e4)

func business(id:int,variant:=0):
	box(0,0,0,0.985,0.985,0.033,PATH)
	if id==82:
		for i in 8:
			box(0,0.11*i-0.39,0.034,0.88,0.094,0.026,0x385e73)
	elif id in [52,57,58,59,83,85,86,91,92,98,100]:
		district_site(id)
	elif id==53:
		shed(0,-0.173,0.035,0.689,0.417,0.239,IVORY,TERRACOTTA)
		for x in [-0.256,0,0.256]:
			round_part(x,0.244,0.034,0.032,0.033,0.089,OAK)
			round_part(x,0.244,0.123,0.085,0.085,0.017,IVORY)
			round_part(x,0.244,0.14,0.009,0.009,0.152,OAK)
			round_part(x,0.244,0.292,0.128,0.013,0.057,COPPER if x==0 else TERRACOTTA)
			for z in [0.121,0.366]:box(x,z,0.034,0.069,0.059,0.055,OAK)
	elif id==54:
		for x in [-0.206,0.206]:
			shed(x,-0.103,0.034,0.377,0.585,0.305,0xa7593a,SLATE)
			for j in 3:
				box(x,0.251+j*0.075,0.034,0.304,0.045,0.096 if j==1 else 0.055,OAK)
			box(x,0.239,0.28,0.371,0.134,0.034,0xc5983b)
	elif id==24:
		round_part(0,0,0.034,0.232,0.129,0.692,STONE,12)
		round_part(0,0,0.726,0.188,0,0.201,TERRACOTTA,12)
		box(0,0.217,0.035,0.084,0.031,0.147,OAK)
		for j in 4:
			painting=Transform3D(Basis(Vector3.BACK,TAU*(j/4.0+variant/24.0)),Vector3(0,0.663,0.252))
			box(0,0,0,0.032,0.028,0.459,OAK)
			box(0.054,0,0.111,0.087,0.018,0.329,IVORY)
			for k in 4:box(0.054,0.012,0.137+k*0.089,0.088,0.013,0.012,OAK)
		painting=Transform3D.IDENTITY
	elif id==31:
		round_part(0,0,0.034,0.424,0.457,0.244,WINDOW,16)
		round_part(0,0,0.278,0.479,0.226,0.129,IVORY,16)
		round_part(0,0,0.407,0.226,0.149,0.048,COPPER,16)
		for i in 16:box(cos(i*PI/8)*0.439,sin(i*PI/8)*0.439,0.036,0.031,0.031,0.245,IVORY)
	elif id==77:
		for j in 24:
			painting=Transform3D(Basis(Vector3.UP,TAU*j/24),Vector3.ZERO)
			box(0,0.345,0.034,0.125,0.161,0.01,SLATE)
			box(0,0.424,0.046,0.127,0.026,0.009,TERRACOTTA if j%2 else IVORY)
		painting=Transform3D.IDENTITY
		shed(0,-0.066,0.034,0.416,0.182,0.122,IVORY,TERRACOTTA)
		for i in 4:box(-0.152+i*0.098,0.111,0.034,0.067,0.122,0.039,[GOLD,COPPER,GLASS,TERRACOTTA][i])
	elif id==76:
		box(0,0.178,0.035,0.968,0.313,0.012,SLATE)
		for i in 9:box(-0.408+i*0.102,0.178,0.047,0.068,0.014,0.003,IVORY)
		for x in [-0.408,0.408]:
			for j in 6:box(x,0.058+j*0.048,0.048,0.092,0.023,0.003,IVORY)
		shed(-0.115,-0.207,0.035,0.59,0.291,0.142,GLASS,IVORY)
		round_part(0.309,-0.215,0.034,0.064,0.047,0.304,STONE)
		round_part(0.309,-0.215,0.338,0.087,0.115,0.083,WINDOW)
		round_part(0.309,-0.215,0.421,0.119,0.1,0.023,IVORY)
	elif id==70:
		box(0,0,0.034,0.942,0.63,0.032,HEDGE)
		box(0,0,0.066,0.012,0.63,0.005,IVORY)
		for t in [-1,1]:
			for j in 3:box(0,t*(0.344+j*0.053),0.034,0.872,0.052,0.053*(j+1),0x3d7991)
			for z in [-0.112,0.112]:box(t*0.401,z,0.066,0.018,0.018,0.113,IVORY)
			box(t*0.401,0,0.179,0.018,0.241,0.017,IVORY)
	elif id==93:
		for i in 5:
			var x:=i*0.174-0.348
			for z in [-0.413,0.413]:box(x,z,0.034,0.031,0.028,0.173,OAK)
			for j in 6:
				shrub(x,-0.32+j*0.128,0.142,0.089,HEDGE)
				shrub(x+0.071,-0.32+j*0.128,0.125,0.029,0x713865)
	elif id==2:
		round_part(0,0,0.034,0.106,0.058,0.677,IVORY)
		round_part(0,0,0.711,0.078,0.078,0.142,GOLD)
		for j in 12:
			painting=Transform3D(Basis(Vector3.UP,j*TAU/12),Vector3.ZERO)
			box(0,0.33,0.034,0.022,0.022,0.093,SLATE)
			painting=painting*Transform3D(Basis(Vector3.RIGHT,-0.46),Vector3(0,0.127,0.33))
			box(0,0,0,0.149,0.194,0.026,0x78acb9)
		painting=Transform3D.IDENTITY
	elif id==6:
		block(0.23,-0.21,0.033,0.31,0.32,1,0.25,0xb86b41)
		roof(0.23,-0.21,0.304,0.37,0.36,0.129,TERRACOTTA)
		for p in [Vector2(-0.23,-0.19),Vector2(0.19,0.225),Vector2(-0.23,0.225)]:
			box(p.x,p.y,0.038,0.31,0.24,0.098,OAK)
			for t in [-1,1]: box(p.x+0.143*t,p.y,0.04,0.016,0.018,0.22,OAK)
			for j in 6:
				box(p.x-0.15+j*0.06,p.y,0.256,0.06,0.29,0.04,COPPER if j%2 else IVORY)
				box(p.x-0.13+j*0.051,p.y,0.14,0.045,0.22,0.04,[GOLD,TERRACOTTA,HEDGE][j%3])
	elif id in [1,49]:
		round_part(0,0,0,0.057,0.036,1.11,IVORY)
		if id==1:
			for y in [0.79,1.0]: box(0,0,y,0.67,0.056,0.08,OAK)
		else:
			for i in 3:
				painting=Transform3D(Basis(Vector3.BACK,TAU*i/3+TAU*variant/24.0),Vector3(0,1.09,0.069))
				box(0,0,0,0.053,0.032,0.5,IVORY)
				box(0,0,0.49,0.054,0.032,0.064,TERRACOTTA)
			painting=Transform3D.IDENTITY
	elif id==3:
		block(-0.18,0.04,0.035,0.38,0.56,2,0.145,0xd5c7ad)
		roof(-0.18,0.04,0.348,0.41,0.60,0.13,SLATE,0.95)
		for j in 3:
			box(0.25,(j-1)*0.23,0.04,0.17,0.17,0.21,0x59656a)
			for t in [-1,1]:
				round_part(0.25+t*0.054,(j-1)*0.23,0.25,0.025,0.016,0.09,IVORY,8)
		for t in [-1,1]: box(0.41,t*0.39,0.04,0.02,0.02,0.46,OAK)
		box(0.41,0,0.49,0.019,0.84,0.024,OAK)
	elif id in [22,26,30,13,89]:
		var w:=0.72
		var col:=0xb16c50 if id in [26,30] else 0xd3c3a7
		block(0,-0.08,0.035,w,0.56,2,0.17,col)
		roof(0,-0.08,0.398,w+0.07,0.61,0.175,SLATE,0.90)
		box(0.25,-0.18,0.50,0.073,0.075,0.17,0xa96f52)
		if id==13:tower(-0.218,-0.037,true)
		if id==89:
			for x in [-0.302,0.302]:
				block(x,0.242,0.035,0.203,0.336,2,0.165,STONE)
				roof(x,0.242,0.386,0.229,0.377,0.124,COPPER)
		if id==30:
			for t in [-1,1]:
				box(t*0.18,0.216,0.04,0.24,0.034,0.215,0x954936)
				for q in 6: box(t*0.18,0.236,0.07+q*0.027,0.224,0.006,0.008,0x643b30)
		else:
			box(0,0.28,0.035,0.22,0.20,0.13,STONE)
			for t in [-1,1]: box(t*0.115,0.34,0.055,0.028,0.032,0.24,IVORY)
			roof(0,0.30,0.30,0.27,0.23,0.085,SLATE)
			if id==22: 
				box(0,0.225,0.34,0.035,0.025,0.10,0xb94432)
				box(0,0.226,0.37,0.10,0.025,0.035,0xb94432)
		for t in [-1,1]: shrub(t*0.39,0.36,0.04,0.045,HEDGE)
	elif id==16:
		# Fenced municipal disposal yard, office, roofed sorting area and loader.
		box(0,0,0.033,0.90,0.90,0.008,0x9f8a62)
		shed(0.26,-0.28,0.043,0.33,0.28,0.21,0xc5b495,SLATE)
		for x in [-0.39,0.39]:
			for j in 6:box(x,-0.38+j*0.15,0.04,0.018,0.018,0.17,0x7f837b)
			box(x,0,0.12,0.012,0.77,0.027,0x90998b)
		for j in 6:
			box(-0.39+j*0.15,-0.40,0.04,0.018,0.018,0.17,0x7f837b)
		box(0,-0.40,0.12,0.80,0.012,0.03,0x90998b)
		for j in 3:
			box(-0.25+j*0.21,0.28,0.045,0.18,0.22,0.12,0x817d70)
			box(-0.25+j*0.21,0.28,0.165,0.16,0.19,0.025,0x566c57)
		for j in 10+variant*18:
			var x:=sin(j*4.81)*0.25
			var z:=cos(j*3.71)*0.18+0.01
			box(x,z,0.044+0.014*(j%3),0.055,0.065,0.025,[0x6e6052,0xa39b82,0x68867a,0xbb8050][j%4])
		box(-0.25,-0.22,0.072,0.19,0.13,0.085,0xc59d45)
		box(-0.27,-0.22,0.15,0.09,0.086,0.083,GLASS)
		for x in [-0.32,-0.19]:
			for z in [-0.285,-0.155]:wheel(x,z,0.07,0.045,0x393732)
		box(-0.12,-0.22,0.05,0.09,0.16,0.04,0x595b55)
	elif id==20:
		# Urban mine / recyclable goods sorting shed and salvage piles.
		box(0,0,0.034,0.91,0.91,0.011,0x9f8a62)
		shed(0.04,-0.17,0.045,0.68,0.43,0.22,0xa3977f,SLATE)
		box(0.04,0.05,0.045,0.38,0.028,0.19,0x3f4643)
		for i in 3:
			box(-0.28+i*0.23,0.28,0.05,0.18,0.21,0.10,[0x688170,0xad8a4c,0x627f91][i])
			box(-0.28+i*0.23,0.28,0.15,0.19,0.22,0.02,0xa29a83)
		for j in 20:
			shrub(-0.36+0.07*(j%4),-0.39+0.04*(j/4),0.055,0.045,[0x7c7769,0x918d83,0x535950][j%3])
		for j in 4:box(0.38,-0.32+j*0.1,0.05,0.10,0.083,0.08,0xb29365)
	elif id in [8,15,97]:
		mine(id)
	elif id in [27,29]:workshop(id)
	elif id in [10,12,18,28,51,71,72,73,74,81,84,87,94,95,96,99]:
		industry(id)
	elif id==56:
		# Original terminal has a central brick ticket hall and green roof wings.
		box(0,0,0.034,0.94,0.90,0.013,0x9f8a62)
		block(0,-0.22,0.049,0.43,0.34,1,0.22,0xc9b196)
		roof(0,-0.22,0.28,0.49,0.39,0.13,COPPER)
		box(0,-0.035,0.05,0.14,0.02,0.20,WINDOW)
		for side in [-1,1]:
			roof(side*0.32,-0.01,0.25,0.29,0.41,0.095,COPPER)
			for z in [-0.18,0.15]:
				box(side*0.43,z,0.045,0.029,0.029,0.207,OAK)
			box(side*0.32,0.05,0.071,0.20,0.12,0.036,OAK)
			box(side*0.23,0.28,0.05,0.035,0.09,0.006,IVORY)
			box(side*0.38,0.29,0.046,0.10,0.28,0.008,0x66666a)
		round_part(0,0.28,0.05,0.14,0.13,0.017,STONE,12)
		for j in 8: shrub(cos(j*TAU/8)*0.1,0.28+sin(j*TAU/8)*0.1,0.07,0.038,HEDGE)
	elif id==55:
		box(0,-0.16,0.035,0.74,0.03,0.38,0x426b77)
		for t in [-1,1]: box(t*0.353,0,0.035,0.042,0.36,0.38,0x668c97)
		box(0,0,0.418,0.83,0.46,0.054,COPPER)
		box(0,-0.04,0.14,0.58,0.133,0.041,OAK)
		box(0.4,0.28,0.035,0.022,0.023,0.49,SLATE)
		box(0.4,0.28,0.48,0.14,0.033,0.111,GOLD)
	elif id==78:
		for j in [-1,1]:
			painting=Transform3D(Basis(Vector3.BACK,-j*0.34),Vector3(-j*0.144,0,0))
			box(0,0,0,0.027,0.078,0.46,SLATE)
		for i in 16:
			painting=Transform3D(Basis(Vector3.BACK,TAU*i/16+TAU*variant/24.0),Vector3(0,0.49,0))
			box(0,0,0,0.013,0.017,0.416,IVORY)
			box(0,0,0.407,0.168,0.026,0.024,TERRACOTTA)
			if i%2==0:
				var pt:=painting*Vector3(0,0.413,0)
				painting=Transform3D.IDENTITY
				box(pt.x,0,pt.y-0.085,0.09,0.1,0.085,[COPPER,GOLD,TERRACOTTA][i%3])
		painting=Transform3D.IDENTITY
		for x in [-0.32,0.32]: round_part(x,0.29,0.05,0.145,0,0.24,TERRACOTTA)
	elif id==105:
		block(0,-0.07,0.04,0.69,0.58,2,0.182,0xa44831)
		box(0,0.258,0.2,0.79,0.22,0.084,GOLD)
		box(0,0.372,0.217,0.748,0.024,0.05,IVORY)
		for i in 9: box(-0.32+i*0.08,0.386,0.228,0.025,0.01,0.024,TERRACOTTA)
		for i in 5: box(-0.2+i*0.1,0.21,0.29,0.063,0.064,0.22-absf(i-2)*0.035,STONE)
	elif id==41:
		round_part(0,0,0.035,0.26,0.26,0.22,STONE,12)
		round_part(0,0,0.256,0.214,0.214,0.012,0x3c66a5,12)
		for i in [-1,1]:box(i*0.22,0,0.24,0.043,0.045,0.34,OAK)
		round_part(0,0,0.566,0.363,0.356,0.033,0x276462,12)
		round_part(0,0,0.599,0.356,0.067,0.141,COPPER,12)
		round_part(0,0,0.74,0.068,0.01,0.066,GOLD,8)
		for j in 12:
			var a:=j*TAU/12
			round_part(cos(a)*0.35,sin(a)*0.35,0.544,0.019,0.024,0.03,STONE,6)
	elif id==23:launch_pad(variant)
	elif id==25:monument(variant)
	else:
		var floors:int={67:7,68:6,69:5,90:4}.get(id,2)
		var col:int={67:0x72b9c8,68:0x49505b,69:0xd9b273,90:0xdcb49a}.get(id,IVORY)
		block(0,0,0.04,0.71,0.59,floors,0.18,col)
		var top:=0.067+floors*0.18
		box(0,0,top,0.708,0.58,0.043,COPPER if id%2 else SLATE)
		if id==69:
			for i in 3:box(0,0,top+0.043+i*0.125,0.54-i*0.131,0.42-i*0.08,0.126,0xe2c190)
			round_part(0,0,top+0.42,0.026,0,0.257,GOLD)
		elif id in [67,68]:
			for side in [-1,1]:
				for j in 4:box(-0.321+0.214*j,side*0.305,0.04,0.03,0.036,top,0x9cd7dd if id==67 else 0xb88249)
		elif id==90:
			box(0,0.379,0.225,0.462,0.178,0.036,0x9e3132)
			for x in [-0.205,0.205]:round_part(x,0.436,0.034,0.018,0.018,0.195,GOLD)
			roof(0,0,top+0.043,0.743,0.63,0.152,SLATE)
		elif id==88:
			box(0,0,top+0.046,0.098,0.388,0.012,0xcf392d)
			box(0,0,top+0.045,0.388,0.098,0.014,0xcf392d)
		elif id in [30,63]:
			for i in 3: box((i-1)*0.206,0.32,0.042,0.153,0.048,0.152,SLATE)
		else:
			box(-0.151,-0.1,top+0.044,0.26,0.25,0.072,STONE)
			tree(-0.355,0.36,0.38,0)

# Real 3D equine silhouettes with gait poses. The quarter-tile size and
# earthy coach colors follow the original horse traffic and carriage art.
func horse(x:float,z:float,gait:int,coat:int):
	var step:=sin(TAU*gait/8.0)
	box(x-0.015,z,0.090,0.185,0.084,0.091,coat)
	round_part(x-0.075,z,0.083,0.053,0.047,0.102,coat,8)
	round_part(x+0.062,z,0.087,0.048,0.041,0.106,coat,8)
	var save:=painting
	painting=save*Transform3D(Basis(Vector3.BACK,-0.47),Vector3(x+0.066,0.147,z))
	box(0,0,0,0.064,0.055,0.10,coat)
	box(-0.031,0,0,0.025,0.057,0.104,0x44291c)
	painting=save
	box(x+0.111,z,0.211,0.093,0.052,0.043,coat)
	box(x+0.146,z,0.204,0.039,0.048,0.034,0x68422b)
	for side in [-1,1]:
		box(x+0.082,z+side*0.015,0.250,0.016,0.014,0.035,coat)
		box(x+0.129,z+side*0.027,0.234,0.010,0.005,0.010,0x231b16)
		for front in [-1,1]:
			var swing:float=step*front*side*0.42
			painting=save*Transform3D(Basis(Vector3.BACK,swing),Vector3(x+front*0.063,0.102,z+side*0.027))
			box(0,0,-0.093,0.021,0.021,0.104,coat)
			box(0.008,0,-0.102,0.035,0.028,0.025,0x31271d)
			painting=save
	painting=save*Transform3D(Basis(Vector3.BACK,-0.45),Vector3(x-0.11,0.129,z))
	box(0,0,-0.102,0.025,0.034,0.11,0x44291c)
	painting=save
	box(x+0.044,z,0.184,0.073,0.085,0.025,0x543727)

func wheel(x:float,z:float,y:float,r:float,col:int):
	var save:=painting
	painting=save*Transform3D(Basis(Vector3.RIGHT,PI/2),Vector3(x,y,z))
	round_part(0,0,-0.013,r,r,0.026,col,12)
	round_part(0,0,0.014,r*0.63,r*0.63,0.005,0xba905c,10)
	round_part(0,0,0.020,r*0.19,r*0.19,0.008,0x554832,8)
	painting=save

func moving_model(id:int,gait:int):
	if id==322:
		var flap:=sin(TAU*gait/8.0)*0.075
		box(0,0,0,0.095,0.044,0.039,IVORY)
		box(0.050,0,0.016,0.04,0.033,0.029,IVORY)
		box(0.078,0,0.018,0.028,0.015,0.013,GOLD)
		for side in [-1,1]:
			var a:=Vector3(0.031,0.022,side*0.018)
			var b:=Vector3(-0.010,flap,side*0.14)
			var c:=Vector3(-0.05,flap*0.8,side*0.11)
			face(a,b,c,Vector3(-0.032,0.02,side*0.018),0xeee9de)
			face(b,Vector3(-0.016,flap,side*0.16),Vector3(-0.05,flap*0.8,side*0.11),c,SLATE)
		return
	if id in [304,305,306,307]:
		var coach:=id!=304
		horse(0.105 if coach else 0.0,-0.03 if id==306 else 0.0,gait,0x93623b if id!=307 else 0xb18b65)
		if coach:
			var color:=0x315b5a if id==305 else (0x984633 if id==306 else 0x6c5137)
			box(-0.155,0,0.052,0.22,0.135,0.053,OAK)
			box(-0.166,0,0.098,0.18,0.13,0.073,color)
			if id==305:
				box(-0.165,0,0.169,0.175,0.12,0.095,GLASS)
				roof(-0.166,0,0.258,0.20,0.15,0.028,0x345047)
			else:
				for side in [-1,1]: box(-0.15,side*0.06,0.15,0.20,0.016,0.036,color)
			for side in [-1,1]:
				wheel(-0.18,side*0.08,0.061,0.061,0x443024)
				wheel(-0.065,side*0.08,0.041,0.041,0x443024)
				box(-0.01,side*0.053,0.10,0.23,0.013,0.012,OAK)
				# Oil lamps mounted on the carriage, not on the horse.
				box(-0.055,side*0.082,0.188,0.028,0.022,0.036,0x504132)
				box(-0.042,side*0.082,0.195,0.007,0.016,0.021,HEADLAMP)
		return
	if id in [301,308]:
		var pose:=sin(TAU*gait/8.0)*0.52
		var shirt:=0x7a5846 if id==301 else 0x547589
		round_part(0,0,0.135,0.035,0.032,0.075,shirt,7)
		round_part(0,0,0.21,0.025,0.024,0.045,0xd5a77d,8)
		round_part(0,0,0.248,0.026,0.017,0.012,0x55412f,8)
		var save:=painting
		for side in [-1,1]:
			painting=save*Transform3D(Basis(Vector3.BACK,pose*side),Vector3(0,0.14,side*0.018))
			box(0,0,-0.128,0.022,0.023,0.132,0x524d47 if id==301 else 0x60534c)
			box(0.007,0,-0.139,0.043,0.026,0.018,OAK)
			painting=save*Transform3D(Basis(Vector3.BACK,-pose*side),Vector3(0,0.192,side*0.040))
			box(0,0,-0.071,0.020,0.020,0.072,shirt)
			box(0,0,-0.079,0.022,0.022,0.018,STONE)
		painting=save
		if id==308: round_part(0,0,0.083,0.051,0.029,0.080,0x7b554a,8)
		return
	if id in [303,314,315]:
		var length:=0.8 if id==315 else (0.53 if id==314 else 0.36)
		var width:=length*0.39
		box(0,0,-0.012,length*0.73,width,0.051,0x593827)
		for side in [-1,1]:
			box(0,side*width/2,0.021,length*0.72,0.017,0.023,IVORY)
		for end in [-1,1]:
			var save:=painting
			painting=save*Transform3D(Basis(Vector3.UP,0.4*end),Vector3(end*length*0.36,0,0))
			box(end*length*0.06,0,0,length*0.2,width*0.82,0.047,0x744c2d)
			painting=save
		box(-length*0.11,0,0.041,length*0.38,width*0.72,0.075,IVORY)
		box(-length*0.11,0,0.104,length*0.42,width*0.81,0.02,COPPER)
		if id==314:
			for j in 3: round_part(length*0.23,(j-1)*width*0.22,0.035,0.024,0.026,0.035,0xb28e59,7)
			box(0.09,0,0.04,0.012,0.012,0.17,OAK)
			if gait==1:
				# Seated angler, rod and a taut line reaching the water.
				box(0.14,0,0.061,0.047,0.052,0.078,0x526d62)
				round_part(0.15,0,0.139,0.026,0.023,0.042,STONE,7)
				round_part(0.15,0,0.177,0.037,0.026,0.016,SLATE,7)
				rod(Vector3(0.15,0.126,0),Vector3(0.27,0.24,0.16),0.009,OAK)
				rod(Vector3(0.27,0.24,0.16),Vector3(0.27,-0.015,0.16),0.003,0xc3c9bd)
		elif id==315:
			for j in 3:
				box(length*(0.12+j*0.09),0,0.031,length*0.08,width*0.65,0.062,[0xb96b46,0x6a8080,0x8b7753][j])
			round_part(-length*0.22,0,0.12,0.025,0.02,0.10,SLATE,8)
		# Navigation lights: forward lantern, port red, starboard green.
		box(length*0.37,0,0.058,0.020,0.020,0.025,HEADLAMP)
		box(-length*0.11,-width*0.46,0.119,0.020,0.020,0.022,TAILLAMP)
		box(-length*0.11,width*0.46,0.119,0.020,0.020,0.022,NAV_GREEN)
		return
	if id>=316 and id<=321:
		rail_vehicle(id)
		return
	var length:=0.61 if id in [302,313] else 0.38
	var width:=0.145 if id!=313 else 0.19
	var color:int={300:0x4a8383,302:0xb77d37,309:0xb84532,310:0xe1d9c2,311:0x345776,312:0x9c7950,313:0x497575}.get(id,0x4a8383)
	box(0,0,0.031,length,width,0.073,color)
	box(0.03,0,0.104,length*0.52,width*0.87,0.054,GLASS)
	box(0.025,0,0.158,length*0.58,width*0.92,0.016,IVORY if id in [310,302] else color)
	for side in [-1,1]:
		for j in [-1,1]: wheel(j*length*0.32,side*width*0.50,0.033,0.034,0x292726)
		box(length*0.5,side*width*0.32,0.062,0.008,0.035,0.021,HEADLAMP)
		box(-length*0.5,side*width*0.32,0.062,0.008,0.028,0.018,TAILLAMP)
	if id in [309,310,311]: box(0,0,0.175,0.078,0.04,0.018,0xc74b35 if id==309 else 0x3e7db1)

# Historic consist models based on City Evolution's own era sprites.
# All carriages fit within RailVisual::spacing, with wheels aligned on the track.
func rail_vehicle(id:int):
	var base_col:=0x302b26
	var frame_col:=0x9c3228
	var coach:=id in [319,320]
	var steam:=id in [316,317]
	box(0,0,0.041,0.78,0.198,0.059,base_col)
	for side in [-1,1]:
		for x in [-0.26,-0.085,0.085,0.26]:
			wheel(x,side*0.105,0.045,0.046 if steam else 0.038,frame_col if steam else base_col)
		if steam: box(0,side*0.114,0.043,0.48,0.014,0.016,0xb0a28b)
	box(-0.40,0,0.063,0.045,0.052,0.035,base_col)
	box(0.40,0,0.063,0.045,0.052,0.035,base_col)
	if steam:
		var body:=0x343c35 if id==316 else 0x253b36
		# horizontal boiler, cab, running board, articulated wheels and funnel.
		box(0.055,0,0.11,0.56,0.18,0.034,body)
		var saved:=painting
		painting=Transform3D(Basis(Vector3.FORWARD,-PI/2),Vector3(-0.11,0.19,0))
		round_part(0,0,0,0.088,0.088,0.43,body,12)
		painting=saved
		box(-0.25,0,0.13,0.22,0.20,0.20,body)
		for side in [-1,1]: box(-0.24,side*0.103,0.21,0.13,0.009,0.075,GLASS)
		box(-0.25,0,0.33,0.24,0.225,0.027,SLATE)
		round_part(0.28,0,0.24,0.032,0.038,0.115,base_col,10)
		round_part(0.10,0,0.24,0.042,0.029,0.055,0xa78744,10)
		box(0.37,0,0.15,0.023,0.18,0.045,frame_col)
		box(0.38,0,0.195,0.012,0.044,0.039,HEADLAMP)
	elif id==321:
		# Modern electric locomotive: long body, enclosed cab, pantograph.
		box(0,0,0.105,0.735,0.205,0.187,0x436b79)
		box(0,0,0.287,0.75,0.215,0.025,SLATE)
		for side in [-1,1]:
			box(0.23,side*0.105,0.214,0.15,0.008,0.060,GLASS)
			box(0,side*0.109,0.157,0.73,0.009,0.025,IVORY)
			for j in 4: box(-0.27+j*0.072,side*0.106,0.216,0.036,0.007,0.042,0x304850)
		box(0.37,0,0.206,0.012,0.18,0.060,GLASS)
		box(-0.12,0,0.323,0.19,0.085,0.017,SLATE)
		for rotation in [-0.55,0.55]:
			var saved:=painting
			painting=Transform3D(Basis(Vector3.FORWARD,rotation),Vector3(-0.12,0.39,0))
			box(0,0,0,0.18,0.017,0.014,SLATE)
			painting=saved
		box(-0.12,0,0.44,0.125,0.16,0.014,SLATE)
	elif coach:
		var body:=0x805638 if id==319 else 0x3e6776
		box(0,0,0.105,0.73,0.205,0.192,body)
		box(0,0,0.29,0.75,0.224,0.024,SLATE)
		for side in [-1,1]:
			for j in 5:
				box((j-2)*0.128,side*0.105,0.202,0.086,0.007,0.063,WINDOW)
			box(0,side*0.108,0.174,0.72,0.008,0.018,IVORY)
	else:
		box(0,0,0.105,0.71,0.205,0.176,0x42605b)
		box(0.20,0,0.28,0.245,0.218,0.027,SLATE)
		box(0.34,0,0.206,0.012,0.17,0.055,GLASS)
		for side in [-1,1]:
			box(0.21,side*0.105,0.207,0.10,0.009,0.06,GLASS)
			box(0,side*0.108,0.159,0.69,0.008,0.024,0xd8b346)
			for j in 4:box(-0.25+j*0.065,side*0.107,0.216,0.027,0.006,0.045,SLATE)
		round_part(-0.05,0,0.28,0.023,0.023,0.031,base_col,8)
	for side in [-1,1]:
		if not coach:box(0.374,side*0.064,0.12,0.014,0.026,0.025,HEADLAMP)
		box(-0.374,side*0.068,0.12,0.014,0.024,0.020,TAILLAMP)

# A thin 3D timber/metal cable segment, with an orthonormal frame.
func rod(a:Vector3,b:Vector3,w:float,col:int):
	var d:=b-a
	if d.length_squared()<0.000001:return
	var save:=painting
	var axis:=d.normalized()
	var right:=axis.cross(Vector3.FORWARD).normalized()
	if right.length_squared()<0.01:right=axis.cross(Vector3.RIGHT).normalized()
	painting=save*Transform3D(Basis(right,axis,right.cross(axis)),a)
	box(0,0,0,w,w,d.length(),col)
	painting=save

const FESTIVE_COLORS:=[0xff735d,0xffdc86,0x78e9b4,0x82c8ff,0xffb8d1]

func holiday_string(a:Vector3,b:Vector3,sag:float,count:int,style:int):
	var prev:=a
	for i in range(1,count+1):
		var t:=float(i)/count
		var at:=a.lerp(b,t)-Vector3.UP*(sin(t*PI)*sag)
		rod(prev,at,0.008,0x294c36)
		if i<count:
			round_part(at.x,at.z,at.y-0.033,0.019,0.013,0.033,FESTIVE_COLORS[(i+style)%5],7)
		prev=at

func effect_model(id:int,v:int):
	if id==423:
		var flap:=sin(v*TAU/8.0)*0.085
		box(0,0,0,0.054,0.043,0.045,0x302237)
		for side in [-1,1]:
			var root:=Vector3(0,0.024,side*0.018)
			var tip:=Vector3(-0.035,flap,side*0.155)
			var mid:=Vector3(-0.092,flap*0.5,side*0.077)
			face(root,tip,mid,Vector3(-0.055,0,side*0.018),0x36263f)
			face(Vector3(-0.055,0,side*0.018),mid,tip,root,0x36263f)
	elif id==424:
		round_part(0,0,0,0.116,0.10,0.215,0x302237,7)
		round_part(0,0,0.215,0.050,0.051,0.050,0xc5b7a8,7)
		rod(Vector3(0.02,0.17,0.038),Vector3(0.02,0.17+0.012*sin(v*TAU/8.0),0.12),0.022,0x754951)
	elif id==421:
		# School swing, with a seated rider on the moving ropes. Variant 24
		# represents a parked empty swing when school is closed.
		var pivot:=Vector3(0,0.17,0)
		var phase:=0.0 if v==24 else sin(v*TAU/24.0)*0.63
		var height:=0.13
		var seat:=pivot+Vector3(0,-cos(phase)*height,sin(phase)*height)
		for side in [-1,1]:
			rod(Vector3(side*0.065,0,0.047),pivot+Vector3(side*0.065,0,0),0.009,SLATE)
			rod(Vector3(side*0.065,0,-0.047),pivot+Vector3(side*0.065,0,0),0.009,SLATE)
			rod(pivot+Vector3(side*0.021,0,0),seat+Vector3(side*0.021,0,0),0.003,OAK)
		rod(pivot+Vector3(-0.077,0,0),pivot+Vector3(0.077,0,0),0.009,SLATE)
		box(seat.x,seat.z,seat.y,0.052,0.037,0.008,OAK)
		if v!=24:
			round_part(seat.x,seat.z,seat.y+0.008,0.020,0.018,0.035,0x547589,8)
			round_part(seat.x,seat.z,seat.y+0.043,0.017,0.016,0.027,0xd5a77d,8)
			for side in [-1,1]:rod(seat+Vector3(side*0.012,0.01,0),seat+Vector3(side*0.012,-0.018,0.036),0.012,SLATE)
	elif id==422:
		# Protest placards animate with the moving crowd.
		moving_model(301,v%8)
		var offset:=sin(v*TAU/8.0)*0.025
		rod(Vector3(0.035,0.13,0.035),Vector3(0.035,0.32+offset,0.035),0.009,OAK)
		box(0.035,0.035,0.28+offset,0.094,0.013,0.065,IVORY)
		box(0.035,0.026,0.31+offset,0.070,0.006,0.010,TERRACOTTA)
	elif id==416:
		var y:=0.095+0.471*(1.0-cos(v*TAU/32.0))
		box(0.06,0.37,y+0.074,0.009,0.009,1.14-y,SLATE)
		box(0.06,0.37,y,0.126,0.105,0.074,IVORY)
		for x in [0.023,0.097]:box(x,0.37,y-0.003,0.013,0.111,0.08,OAK)
	elif id==417:
		box(0,0,-0.081,0.114,0.082,0.078,GOLD)
		round_part(0,0,-0.003,0.047,0.021,0.019,0x564337)
	elif id==418:
		var h:=0.211+0.078*(1-cos(v*TAU/16))
		rod(Vector3(0.014,0.28,0.266),Vector3(0.134,h+0.028,0.266),0.022,OAK)
		box(0.134,0.266,h,0.05,0.046,0.064,SLATE)
		if v==0:
			for j in [-1,1]:rod(Vector3(0.134,0.212,0.266),Vector3(0.134+j*0.055,0.256,0.296),0.011,0xffac36)
	elif id==419:
		var a:=sin(TAU*v/32)*0.334
		var p:=Vector3(0,0.48,0.16)
		var r:=Vector3(cos(a),sin(a),0)
		var head:=p+r*0.3
		rod(p-r*0.3,head,0.058,SLATE)
		box(head.x,head.z,head.y-0.097,0.071,0.085,0.175,0xce522b)
		rod(head,Vector3(0.3,0.06,0.16),0.012,SLATE)
		rod(p-r*0.275,Vector3(-0.28,0.139,0.16),0.026,SLATE)
	elif id==420:
		for j in 8:
			painting=Transform3D(Basis(Vector3.BACK,(j+v/16.0)*PI/4),Vector3.ZERO)
			box(0,0,0,0.042,0.017,0.083,0xbac3bb)
		painting=Transform3D.IDENTITY
	elif id==408:
		for j in 3:
			var saved:=painting
			for side in [-1,1]:
				painting=Transform3D(Basis(Vector3.UP,side*0.38),Vector3(-0.27-j*0.09,0,side*(0.045+j*0.022)))
				box(0,0,0.005,0.10,0.011,0.006,0xc4dde0)
			painting=saved
	elif id==407:
		# Moving mill mechanism: the spoke geometry rotates only while producing.
		var saved:=painting
		painting=Transform3D(Basis(Vector3.BACK,v*TAU/16),Vector3(0,0.095,0))
		for j in 8:
			painting=Transform3D(Basis(Vector3.BACK,v*TAU/16+j*TAU/8),Vector3(0,0.095,0))
			box(0,0,0,0.017,0.035,0.23,OAK)
		painting=saved
	elif id==406:
		# Woodcutter, moving forearm and hat.
		for j in [-1,1]: box(0,0.009*j,0,0.013,0.012,0.055,0x403527)
		round_part(0,0,0.049,0.018,0.021,0.047,IVORY,7)
		round_part(0,0,0.096,0.013,0.012,0.025,0xae7754,7)
		round_part(0,0,0.116,0.023,0.022,0.004,0x6c5029,9)
		round_part(0,0,0.12,0.014,0.011,0.011,0x9d7432,9)
		painting=Transform3D(Basis(Vector3.FORWARD,0.5+0.48*sin(v*TAU/12)),Vector3(0,0.089,0.021))
		box(0,-0.04,0,0.012,0.011,0.043,IVORY)
		painting=Transform3D.IDENTITY
	elif id==400 or id==401:
		var col:=0x847e70 if id==400 else 0x4a4943
		for j in 4:
			var y:float=j*0.14+v*0.018
			shrub(sin(j*0.9+v)*0.05,cos(j*0.7+v)*0.045,y,0.051+j*0.022,col)
	elif id==402:
		for j in 6:
			var a:=TAU*j/6
			round_part(sin(a)*0.085,cos(a)*0.085,0,0.055,0.012,0.19+0.06*sin(v*0.8+j),0xe56b23,7)
			round_part(sin(a)*0.085,cos(a)*0.085,0,0.034,0.008,0.12+0.04*cos(j+v),0xffc45c,7)
	elif id==403:
		# Layered evergreen, spiral lights and a gold star; gifts at its foot.
		round_part(0,0,0,0.046,0.034,0.20,OAK,9)
		for j in 5:
			var r:=0.25-j*0.043
			round_part(0,0,0.065+j*0.118,r,0.021,0.23,[0x294c36,0x33542e,0x3e673e,0x33542e,0x5b7849][j],15)
			for k in 12:
				var a:=TAU*k/12+j*0.5
				round_part(r*cos(a)*0.93,r*sin(a)*0.93,0.087+j*0.118,0.019,0.016,0.032,FESTIVE_COLORS[(j+k+v)%5],7)
				if k%3==0: shrub(r*cos(a)*0.82,r*sin(a)*0.82,0.125+j*0.118,0.02,0xb7503d)
		# Four-point luminous star, from all viewing angles.
		round_part(0,0,0.742,0.012,0.044,0.044,0xffdc86,8)
		round_part(0,0,0.786,0.044,0,0.055,0xffdc86,8)
		for i in 3:
			var x:float=(i-1)*0.12
			box(x,0.19,0.018,0.10,0.09,0.078,[0xaf4e3e,0x426b59,0xc3a25e][i])
			box(x,0.19,0.097,0.020,0.095,0.007,0xffdc86)
			box(x,0.19,0.098,0.11,0.020,0.008,0xffdc86)
	elif id==404:
		# Garland on two low posts, used at visible building entrances.
		for end in [-1,1]:
			box(end*0.33,0,0,0.028,0.028,0.27,OAK)
			shrub(end*0.33,0,0.26,0.033,0x33542e)
		for k in 15:
			var t:=k/14.0
			shrub(lerpf(-0.33,0.33,t),0,0.24-sin(t*PI)*0.045,0.023,0x33542e)
		holiday_string(Vector3(-0.33,0.267,0.012),Vector3(0.33,0.267,0.012),0.05,15,v)
	elif id==410:
		# Arched festoon across a road: poles on the shoulders, clear of traffic.
		for side in [-1,1]:
			round_part(side*0.425,0,0.035,0.037,0.024,0.055,STONE,9)
			box(side*0.425,0,0.086,0.025,0.025,0.72,0x4a4438)
			box(side*0.425,0,0.805,0.064,0.064,0.050,0xffdc86)
		holiday_string(Vector3(-0.425,0.82,0),Vector3(0.425,0.82,0),0.09,12,v)
	elif id==411:
		# Snowman: rounded body, scarf, carrot, coal and top hat.
		shrub(0,0,0,0.13,0xe4edf1)
		shrub(0,0,0.165,0.10,0xeaf2f4)
		shrub(0,0,0.29,0.075,0xf2f5f3)
		round_part(0,0,0.285,0.092,0.081,0.028,0xb7503d,12)
		box(0.054,0.07,0.246,0.034,0.018,0.066,0xb7503d)
		for x in [-0.031,0.031]: shrub(x,0.064,0.358,0.011,0x302a28)
		box(0,0.081,0.326,0.022,0.061,0.021,0xdf7b35)
		for y in [0.20,0.24]: shrub(0,0.094,y,0.009,0x302a28)
		for side in [-1,1]: rod(Vector3(side*0.076,0.228,0),Vector3(side*0.20,0.30,0.016),0.017,OAK)
		round_part(0,0,0.41,0.091,0.091,0.019,0x3b3c3f,12)
		round_part(0,0,0.43,0.057,0.054,0.08,0x3b3c3f,12)
	elif id==412:
		# A small decorated street lantern (visible by day, glowing at night).
		round_part(0,0,0.03,0.039,0.025,0.053,STONE,8)
		box(0,0,0.08,0.024,0.024,0.49,0x4a4438)
		box(0,0,0.57,0.073,0.073,0.077,0xffdc86)
		roof(0,0,0.65,0.102,0.102,0.044,0x4a4438,0.0)
	elif id==413:
		# Pose 0/1 crouching, 2 winding up, 3 releasing, 4 extending,
		# 5/6 catching or ducking, 7 standing. Local +Z faces the opponent.
		var coat:int=0x477caa if v<8 else 0xaf4e3e
		var phase:=v%8
		var crouch:float=[0.065,0.05,0.0,0.0,0.0,0.04,0.065,0.0][phase]
		for side in [-1,1]:
			box(side*0.037,0,0,0.053,0.078,0.12-crouch*0.6,0x394049)
		box(0,0,0.11-crouch,0.14,0.105,0.145,coat)
		shrub(0,0,0.25-crouch,0.054,0xd9b089)
		# Knitted hat and scarf are regular cloth, not festive emitters.
		round_part(0,0,0.334-crouch,0.061,0.047,0.038,0xe0ac59 if v<8 else 0xb7503d,10)
		box(0,0.043,0.244-crouch,0.115,0.028,0.035,0xebe4d1)
		var hand_y:float=[0.085,0.12,0.30,0.285,0.22,0.24,0.19,0.15][phase]
		var hand_z:float=[0.08,0.09,-0.06,0.16,0.15,0.11,0.10,0.03][phase]
		rod(Vector3(0.067,0.23-crouch,0),Vector3(0.10,hand_y-crouch*0.25,hand_z),0.041,coat)
		rod(Vector3(-0.067,0.23-crouch,0),Vector3(-0.11,0.16-crouch*0.4,0.075 if phase!=6 else 0.13),0.041,coat)
		shrub(0.10,hand_z,hand_y-crouch*0.25-0.018,0.023,0xe3e5dc)
	elif id==414:
		# Santa's sleigh, runners, presents, driver and four galloping reindeer.
		for side in [-1,1]:
			box(-0.68,side*0.18,0.025,0.95,0.035,0.035,GOLD)
			rod(Vector3(-0.20,0.04,side*0.18),Vector3(-0.08,0.14,side*0.18),0.034,GOLD)
		box(-0.68,0,0.10,0.82,0.43,0.20,0xaf4e3e)
		box(-1.03,0,0.25,0.10,0.43,0.25,0xb7503d)
		for i in 4: box(-0.87+i%2*0.15,(i/2-0.5)*0.11,0.31,0.13,0.13,0.13,FESTIVE_COLORS[i])
		box(-0.35,0,0.28,0.19,0.22,0.24,0xb7503d)
		shrub(-0.35,0,0.51,0.085,0xd9b089)
		shrub(-0.30,0,0.49,0.082,0xf2f5f3)
		round_part(-0.35,0,0.62,0.096,0.01,0.15,0xaf4e3e,9)
		shrub(-0.35,0,0.76,0.026,0xf2f5f3)
		for index in 4:
			var x:=0.47+floori(index/2.0)*0.67
			var z:=(-0.24 if index%2==0 else 0.24)
			box(x,z,0.25,0.43,0.16,0.20,0x8d6443)
			rod(Vector3(x+0.15,0.40,z),Vector3(x+0.27,0.63,z),0.11,0x8d6443)
			box(x+0.32,z,0.58,0.20,0.11,0.11,0xa47a50)
			for side in [-1,1]:
				rod(Vector3(x+0.26,0.65,z+side*0.038),Vector3(x+0.19,0.82,z+side*0.10),0.018,IVORY)
				rod(Vector3(x+0.19,0.82,z+side*0.10),Vector3(x+0.31,0.86,z+side*0.12),0.015,IVORY)
				for end in [-1,1]:
					var swing:float=sin(v*TAU/8+side+index)*0.13*end
					rod(Vector3(x+end*0.14,0.29,z+side*0.055),Vector3(x+end*0.14+swing,0.06,z+side*0.07),0.033,0x805839)
			rod(Vector3(-0.24,0.34,z),Vector3(x+0.10,0.36,z),0.013,0x594438)
			if index==2:shrub(x+0.43,z,0.614,0.023,0xff735d)
	elif id==415:
		# Strings follow the actual facade/eaves of each house/market model.
		if v in [4,36]:
			holiday_string(Vector3(-0.36,0.153,0.405),Vector3(-0.08,0.153,0.405),0.017,8,v)
			holiday_string(Vector3(0.01,0.153,0.410),Vector3(0.26,0.153,0.410),0.017,8,v)
		elif v==38:
			for x in [-0.19,0.19]:holiday_string(Vector3(x-0.155,0.161,0.406),Vector3(x+0.155,0.161,0.406),0.017,9,v)
		elif v in [37,39,40]:
			var y:=0.055+(3 if v==40 else 2)*0.113
			for x in [-0.215,0.0,0.215]:holiday_string(Vector3(x-0.11,y,0.430),Vector3(x+0.11,y,0.430),0.015,7,v)
		elif v in [53,54]:
			var eave:=Vector3(0.34,0.272,0.063) if v==53 else Vector3(0.39,0.284,0.31)
			holiday_string(Vector3(-eave.x,eave.y,eave.z),eave,0.031,17,v)
		elif v==6:
			for x in [-0.23,0.19]:holiday_string(Vector3(x-0.17,0.285,0.378),Vector3(x+0.17,0.285,0.378),0.022,10,v)
			holiday_string(Vector3(-0.4,0.285,-0.038),Vector3(-0.06,0.285,-0.038),0.022,10,v)
		elif v==14:
			holiday_string(Vector3(-0.052,0.133,0.039),Vector3(0.122,0.133,0.039),0.010,7,v)
		elif v in [62,107]:
			holiday_string(Vector3(-0.35,0.427,0.284),Vector3(0.35,0.427,0.284),0.035,15,v)
		elif v in [108,207]:
			for x in [-0.29,0.29]:holiday_string(Vector3(x-0.13,0.365,0.32),Vector3(x+0.13,0.365,0.32),0.02,8,v)
		elif v in [109,110]:
			holiday_string(Vector3(-0.335,0.445,0.37),Vector3(0.335,0.445,0.37),0.035,15,v)
		elif v in [64,65,66,103]:
			var y:=0.055+(4 if v==103 else 6)*0.16
			for side in [-1,1]:holiday_string(Vector3(-0.305,y,side*0.285),Vector3(0.305,y,side*0.285),0.035,15,v)
		elif v==104:
			for j in 3:
				var w:=0.68-j*0.184
				var y:=0.045+j*0.444+3*0.148
				holiday_string(Vector3(-w*0.5,y,w*0.5+0.012),Vector3(w*0.5,y,w*0.5+0.012),0.025,10,v+j)
		else:
			var y:=0.26 if v==101 else 0.46
			for side in [-1,1]:holiday_string(Vector3(-0.35,y,side*0.289),Vector3(0.35,y,side*0.289),0.035,15,v)
	elif id==405:
		box(0,0,0.03,0.9,0.10,0.10,0xe9e6d6)
		round_part(0.40,0,0.03,0.050,0.02,0.1,0xe9e6d6,10)
		box(0.10,0,0.05,0.24,0.85,0.038,0xe9e6d6)
		box(-0.35,0,0.07,0.18,0.34,0.028,0xd6d5c2)
		box(-0.37,0,0.07,0.16,0.032,0.17,0x47778a)
		box(0.29,0,0.105,0.17,0.086,0.023,GLASS)
		for t in [-1,1]: box(0.05,t*0.22,0.035,0.18,0.077,0.06,0x676e71)

func water_tile() -> ArrayMesh:
	var key:=Vector2i(21,0)
	if cache.has(key):return cache[key]
	# Four quads per side: 32 triangles, one opaque material/draw per water
	# chunk. Height is below land and the world-space phase matches at seams.
	var plane:=PlaneMesh.new()
	plane.size=Vector2.ONE
	plane.subdivide_width=3
	plane.subdivide_depth=3
	var mesh:=ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,plane.get_mesh_arrays())
	mesh.surface_set_material(0,water_mat)
	mesh.custom_aabb=AABB(Vector3(-0.5,-0.08,-0.5),Vector3(1.0,0.09,1.0))
	cache[key]=mesh
	return mesh

# Preview 40 attractions. Dimensions are normalized to a single parcel.
func tourism(id:int):
	box(0,0,0,0.99,0.99,0.018,PATH)
	if id==111:
		# Alpine lodge, ski run and paired lift cables.
		box(0,0,0.018,0.96,0.96,0.01,0xd3e3e9)
		for i in 9:
			var z:float=-0.406+i*0.09
			var y:float=0.035+(8-i)*0.045
			box(-0.12,z,0.028,0.53,0.091,y-0.028,0x829795)
			painting=Transform3D(Basis(Vector3.RIGHT,atan(0.5)),Vector3(-0.12,y,z))
			box(0,0,0,0.55,0.105,0.032,0xf0f7fa)
			painting=Transform3D.IDENTITY
			if i%2==0:
				box(-0.32,z,y+0.03,0.009,0.009,0.058,OAK)
				box(-0.29,z,y+0.065,0.06,0.008,0.025,TERRACOTTA)
		for z:float in [-0.38,0.0,0.38]:
			var y:=0.40-z*0.5
			box(0.17,z,0.03,0.023,0.023,y-0.03,SLATE)
			box(0.17,z,y,0.17,0.016,0.016,SLATE)
		for x:float in [0.10,0.24]:
			rod(Vector3(x,0.595,-0.38),Vector3(x,0.215,0.38),0.006,GLASS)
			for i in 3:
				var z:float=-0.31+i*0.23+(0.09 if x>0.2 else 0.0)
				var y:=0.40-z*0.5
				box(x,z,y-0.056,0.007,0.007,0.061,GLASS)
				box(x,z,y-0.095,0.068,0.052,0.049,TERRACOTTA)
				box(x,z,y-0.084,0.07,0.054,0.027,GLASS)
		block(0.337,0.22,0.03,0.245,0.31,2,0.088,OAK,true)
		roof(0.337,0.22,0.206,0.29,0.355,0.13,TERRACOTTA,0.76)
		for z:float in [-0.39,-0.19,0.02]:
			for x:float in [-0.44,0.395]:
				round_part(x,z,0.025,0.062,0.004,0.19,0x33542e)
	elif id==112:
		# A striped fairway, water hazard, sand traps and a raised green.
		for i in 12:
			box(-0.44+0.08*i,0,0.018,0.08,0.96,0.016,0x709939 if i%2 else 0x85a352)
		for pos:Vector2 in [Vector2(-0.30,0.24),Vector2(-0.23,0.30),Vector2(-0.19,0.21)]:
			round_part(pos.x,pos.y,0.034,0.113,0.11,0.006,0x388e9f,16)
		for pos:Vector2 in [Vector2(-0.27,-0.10),Vector2(0.10,-0.31),Vector2(0.32,0.0)]:
			round_part(pos.x,pos.y,0.034,0.088,0.079,0.007,0xe4cd8f,12)
		round_part(-0.13,-0.22,0.034,0.163,0.145,0.012,0x99c858,16)
		round_part(-0.13,-0.22,0.046,0.016,0.016,0.002,GLASS)
		box(-0.13,-0.22,0.046,0.009,0.009,0.21,IVORY)
		box(-0.075,-0.22,0.208,0.11,0.009,0.048,0xd63928)
		block(0.264,0.283,0.034,0.304,0.22,1,0.123,IVORY)
		roof(0.264,0.283,0.157,0.361,0.272,0.089,COPPER)
		for x in [-0.39,0.38]:
			for z in [-0.37,-0.19]:tree(x,z,0.174,0)
	else:
		# Copper auditorium with a glass foyer and brass organ-pipe facade.
		box(0,0,0.018,0.94,0.92,0.024,STONE)
		round_part(0,-0.10,0.042,0.366,0.383,0.31,0x97483a,16)
		round_part(0,-0.10,0.352,0.395,0.285,0.105,COPPER,16)
		round_part(0,-0.10,0.457,0.285,0.146,0.044,SLATE,16)
		round_part(0,-0.10,0.501,0.146,0.137,0.02,GOLD,16)
		block(0,0.247,0.042,0.754,0.21,1,0.169,GLASS)
		box(0,0.252,0.211,0.84,0.30,0.028,COPPER)
		for i in 15:
			var x:float=(i-7)*0.05
			round_part(x,0.23,0.239,0.017,0.017,0.084+0.175*absf(sin(i*PI/7)),GOLD)
		for i in 3:
			box(0,0.45-i*0.04,0.042,0.41,0.04,0.013*(i+1),IVORY)
		for x in [-0.39,0.39]:
			round_part(x,0.367,0.042,0.016,0.016,0.17,GOLD)

# Park parcels retain the native path variants. Open lawns alternate with
# trees and furnishings rather than repeating four identical trees per tile.
func city_park(v:int):
	var style:=v%5
	var detail:=v/5
	box(0,0,0,1,1,0.012,0x85a352)
	if style in [1,4]:box(0,0,0.013,0.24,1,0.012,PATH)
	if style in [2,4]:box(0,0,0.014,1,0.24,0.012,PATH)
	if style==4:
		round_part(0,0,0.025,0.21,0.21,0.035,STONE,16)
		round_part(0,0,0.06,0.177,0.177,0.006,0x3c66a5,16)
		round_part(0,0,0.06,0.025,0.019,0.12,STONE,8)
		round_part(0,0,0.17,0.055,0.045,0.024,0x3c66a5,12)
	elif style==0:
		if detail%3==0:tree(-0.23,-0.13,0.73,0)
		elif detail%3==1:tree(0.25,0.22,0.66,2)
		else:
			for x in [-0.23,0.24]:shrub(x,0.1,0.02,0.055,HEDGE)
		for j in 3:
			shrub(-0.25+0.25*j,0.34,0.02,0.035,[0xf1b16c,0xbb747b,0xeebc58][detail%3])
	else:
		var x:=0.35 if style==1 else 0.0
		var z:=0.0 if style==1 else 0.35
		box(x,z,0.075,0.18,0.075,0.022,OAK)
		box(x,z-0.036,0.097,0.18,0.014,0.065,OAK)
		for a in [-1,1]:box(x+a*0.064,z,0.022,0.016,0.056,0.057,SLATE)
		if detail%2==0:tree(-0.34,-0.34,0.54,detail%3)

func get_mesh(id:int,variant:=0) -> ArrayMesh:
	if id==21:return water_tile()
	var key:=Vector2i(id,variant)
	if cache.has(key): return cache[key]
	verts.clear()
	colors.clear()
	normals.clear()
	indices.clear()
	wind_vertices.clear()
	wind_height=0.0
	wind_root=Vector3.ZERO
	wind_has_weight=false
	painting=Transform3D.IDENTITY
	if id in [0,42]:
		var col:int=[0x88ac59,0x87a957,0x84a854,0x91b15e][variant%4]
		box(0,0,-0.24,1.001,1.001,0.24,0xb0aa91 if id==42 else col)
	elif id in [17,79]: waterfront(id,variant%4)
	elif id==14: forestry(variant%3)
	elif id==5: farm(variant%3)
	elif id in [43,44,45]:
		# Keep coastal tree crowns within their own land parcel.
		painting=Transform3D(Basis.IDENTITY.scaled(Vector3(0.79,1.0,0.79)),Vector3.ZERO)
		tree(0,0,0.92+variant*0.085,id-43)
		painting=Transform3D.IDENTITY
	elif id in [7,9,11,46,47,48,60,61]:
		transport(id,variant)
	elif id in [4,33,36,37,38,39,40,64,65,66,101,102,103,104,106]:
		housing(id)
	elif id in [62,107,108,109,110,207]:
		landmark(id)
	elif id in [111,112,113]:tourism(id)
	elif id==114:
		# Private mountain castle: stone curtain walls, keep and pointed towers.
		plot()
		box(0,0,0.03,0.78,0.78,0.28,0xaaa294)
		box(0,-0.12,0.31,0.38,0.38,0.31,0xc4b6a2)
		roof(0,-0.12,0.62,0.44,0.44,0.20,SLATE,0.0)
		for x in [-0.32,0.32]:
			for z in [-0.32,0.32]:
				round_part(x,z,0.035,0.13,0.12,0.49,0xb8aa93,10)
				round_part(x,z,0.525,0.145,0.0,0.23,SLATE,10)
				box(x,z+0.116,0.35,0.045,0.013,0.105,WINDOW)
		for x in [-0.22,0.0,0.22]:
			box(x,0.395,0.23,0.055,0.012,0.07,WINDOW)
			box(x,0.38,0.312,0.09,0.09,0.055,0xaaa294)
		box(0,0.402,0.04,0.16,0.028,0.19,OAK)
		box(0,0.46,0.015,0.19,0.11,0.025,PATH)
	elif id==115:
		plot()
		box(0,-0.20,0.025,0.68,0.33,0.19,0xe7d7b1)
		roof(0,-0.20,0.215,0.73,0.38,0.10,TERRACOTTA)
		for x in [-0.23,0,0.23]:
			box(x,-0.026,0.085,0.12,0.015,0.085,WINDOW)
		box(0.04,0.22,0.025,0.60,0.30,0.015,PATH)
		round_part(0.09,0.24,0.042,0.16,0.16,0.015,0x3c66a5,12)
		for x in [-0.30,0.30]:
			box(x,0.28,0.045,0.08,0.15,0.025,0xe1c397)
			tree(x,-0.02,0.37,1)
	elif id==116:
		plot()
		box(0,0,0.03,0.76,0.63,0.21,0xc4baa2)
		box(0,0,0.24,0.82,0.68,0.065,SLATE)
		box(0,0.345,0.09,0.40,0.015,0.12,WINDOW)
		for x in [-0.28,0.28]:
			box(x,0.04,0.31,0.045,0.045,0.42,0x5b5b58)
		box(0,0.04,0.70,0.64,0.095,0.055,0x676d70)
	elif id==117:
		box(0,0,0,0.105,0.105,1.45,0x686b69)
		box(0,0,1.40,0.35,0.09,0.07,0x555a5b)
		box(0,0,0,0.26,0.26,0.065,0xaba698)
	elif id==323:
		box(0,0,0.01,0.24,0.18,0.16,0xb5553c)
		box(0,0,0.17,0.19,0.14,0.035,0x52565b)
		box(0,0,0.205,0.022,0.022,0.125,0x676d70)
		for side in [-1,1]:
			box(0,side*0.092,0.064,0.18,0.009,0.078,WINDOW)
			box(side*0.122,0,0.064,0.009,0.12,0.078,WINDOW)
	elif id==80:
		box(0,0,0,1,1,0.02,0x8e965b)
		for x in [-0.345,-0.115,0.115,0.345]:
			for j in 3:tree(x,-0.34+j*0.248,0.51,1)
		for j in 3:rod(Vector3(-0.383,0.067,0.261+j*0.086),Vector3(0.204,0.067,0.261+j*0.086),0.077,OAK)
	elif id==75:
		city_park(variant)
	elif id in [19,50]:
		box(0,0,0,1,1,0.01,0x709939)
		box(0,0,0.012,0.15,1,0.009,PATH)
		box(0,0,0.013,1,0.15,0.009,PATH)
		if id==50:round_part(0,0,0.022,0.35,0.35,0.01,0x3c66a5,16)
		else:
			for i in 4: tree(-0.255+0.51*(i%2),-0.255+0.51*floori(i/2.0),0.58,i%3)
	elif id in [32,34]:
		for i in 4:
			box((i-1.5)*0.196,0,0,0.14,0.52,0.062*(i+1),0x493626)
			if id==34: round_part((i-1.5)*0.196,0,0.122,0.197,0,0.55+i*0.076,0xf26a28)
	elif id==409:
		box(0.38,0.38,0.045,0.025,0.025,0.54,0x4b514e)
		box(0.30,0.38,0.55,0.18,0.022,0.022,0x4b514e)
		box(0.22,0.38,0.53,0.072,0.065,0.034,GLASS)
	elif id>=400:
		effect_model(id,variant)
	elif id>=300:
		moving_model(id,variant)
	else: business(id,variant)
	var arrays:=[]
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX]=verts
	arrays[Mesh.ARRAY_NORMAL]=normals
	# Keep mesh pigment separate from the compatibility renderer's instance tint.
	var rg:=PackedVector2Array()
	var ba:=PackedVector2Array()
	for c:Color in colors:
		rg.append(Vector2(c.r,c.g))
		ba.append(Vector2(c.b,c.a))
	arrays[Mesh.ARRAY_TEX_UV]=rg
	arrays[Mesh.ARRAY_TEX_UV2]=ba
	arrays[Mesh.ARRAY_INDEX]=indices
	arrays[Mesh.ARRAY_CUSTOM0]=wind_vertices
	var mesh:=ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES,arrays,[],{},Mesh.ARRAY_CUSTOM_RGBA_FLOAT << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT)
	if wind_has_weight:mesh.custom_aabb=mesh.get_aabb().grow(0.10)
	mesh.surface_set_material(0,mat)
	cache[key]=mesh
	verts=PackedVector3Array()
	colors=PackedColorArray()
	normals=PackedVector3Array()
	indices=PackedInt32Array()
	wind_vertices=PackedFloat32Array()
	return mesh
