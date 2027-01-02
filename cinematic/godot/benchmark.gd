extends Node3D
# Original City Evolution model data is baked once by the native coordinator.
const TITLES = ["Winter Citadel", "Sun through the Pines", "City at Dusk", "Aurora Station", "Floating Cubes"]
var args: Dictionary = {}
var scene_id: int = 0
var quality: int = 0
var driver: String
var material: ShaderMaterial
var camera: Camera3D
var sun: DirectionalLight3D
var environment: Environment
var sky_material: ProceduralSkyMaterial
var hud: Label
var telemetry: Label
var frames: Array[float] = []
var start_ticks: int
var previous_ticks: int
var measurement_ticks: int = -1
var last_hud: int = 0
var warmup: float = 5.0
var duration: float = 25.0
var chunks: int = 0
var max_draw_calls: int = 0
var measured_resolution: Vector2i
var failed: bool = false
var captured_mid: bool = false
var snow_fx: GPUParticles3D
var firefly: OmniLight3D
var lights: Array[OmniLight3D] = []
func fail(message: String) -> void:
	push_error(message)
	failed = true
	get_tree().quit(2)
func _ready() -> void:
	var a := OS.get_cmdline_user_args()
	for item in a:
		var parts := item.split("=", true, 1)
		if parts.size() == 2:
			args[parts[0].trim_prefix("--")] = parts[1]
	scene_id = int(args.get("stage", "0"))
	quality = int(args.get("quality", "0"))
	if scene_id < 0 or scene_id > 4 or quality < 0 or quality > 2:
		fail("Invalid cinematic stage/quality")
		return
	var validation: bool = args.get("validate", "0") == "1"
	driver = RenderingServer.get_current_rendering_driver_name()
	if not validation and (driver != args.get("driver", "") or DisplayServer.get_name() == "headless"):
		fail("Requested driver refused; actual is " + driver)
		return
	var expected_method := "gl_compatibility" if driver == "opengl3" else "forward_plus"
	if not validation and RenderingServer.get_current_rendering_method() != expected_method:
		fail("Unexpected rendering method")
		return
	Engine.max_fps = 0
	if args.get("smoke", "0") == "1":
		warmup = 0.4
		duration = 1.2
	if args.get("vsync", "0") == "0" and not validation:
		DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	get_window().title = "CE Benchmark • " + TITLES[scene_id]
	get_window().size_changed.connect(_resized)
	material = ShaderMaterial.new()
	material.shader = preload("res://city.gdshader")
	if not load_geometry(str(args.get("world", ""))):
		fail("Missing or invalid cinematic geometry")
		return
	build_environment()
	build_hud()
	animate(0.0)
	print("Loaded ", chunks, " bounded geometry chunks | ", TITLES[scene_id], " | ", driver)
	if validation:
		get_tree().quit(0)
		return
	if args.has("width") and args.has("height"):
		measured_resolution = Vector2i(int(args.width), int(args.height))
	else:
		measured_resolution = get_window().size
	if get_window().size != measured_resolution:
		fail("Requested resolution unavailable: " + str(get_window().size))
		return
	start_ticks = Time.get_ticks_usec()
	previous_ticks = start_ticks
func _resized() -> void:
	if measured_resolution != Vector2i.ZERO and get_window().size != measured_resolution:
		fail("Resolution changed while benchmarking")
func load_geometry(path: String) -> bool:
	var f := FileAccess.open(path, FileAccess.READ)
	if f == null or f.get_buffer(8).get_string_from_ascii() != "CEBSCN01":
		return false
	chunks = f.get_32()
	if chunks < 1 or chunks > 1000:
		return false
	for k in chunks:
		var nv := f.get_32()
		var ni := f.get_32()
		if nv < 1 or nv > 60000 or ni < 3 or ni > 600000 or ni % 3 != 0:
			return false
		if f.get_position() + nv * 48 + ni * 4 > f.get_length():
			return false
		var pos := f.get_buffer(nv*12).to_float32_array()
		var nor := f.get_buffer(nv*12).to_float32_array()
		var col := f.get_buffer(nv*16).to_float32_array()
		var uv := f.get_buffer(nv*8).to_float32_array()
		var indices := f.get_buffer(ni*4).to_int32_array()
		var positions := PackedVector3Array()
		var normals := PackedVector3Array()
		var colors := PackedColorArray()
		var uvs := PackedVector2Array()
		positions.resize(nv)
		normals.resize(nv)
		colors.resize(nv)
		uvs.resize(nv)
		for i in nv:
			positions[i] = Vector3(pos[3*i],pos[3*i+1],pos[3*i+2])
			normals[i] = Vector3(nor[3*i],nor[3*i+1],nor[3*i+2])
			colors[i] = Color(col[4*i],col[4*i+1],col[4*i+2],col[4*i+3])
			uvs[i] = Vector2(uv[2*i],uv[2*i+1])
		for idx in indices:
			if idx < 0 or idx >= nv:
				return false
		var arrays: Array = []
		arrays.resize(Mesh.ARRAY_MAX)
		arrays[Mesh.ARRAY_VERTEX] = positions
		arrays[Mesh.ARRAY_NORMAL] = normals
		arrays[Mesh.ARRAY_COLOR] = colors
		arrays[Mesh.ARRAY_TEX_UV] = uvs
		arrays[Mesh.ARRAY_INDEX] = indices
		var mesh := ArrayMesh.new()
		mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
		mesh.surface_set_material(0, material)
		var instance := MeshInstance3D.new()
		instance.mesh = mesh
		instance.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_DOUBLE_SIDED
		if scene_id == 1: instance.extra_cull_margin = 24.0
		elif scene_id == 4: instance.extra_cull_margin = 1.0
		add_child(instance)
	return f.get_position() == f.get_length()
func build_environment() -> void:
	camera = Camera3D.new()
	camera.fov = 60
	camera.near = .15
	camera.far = 180
	add_child(camera)
	camera.current = true
	environment = Environment.new()
	environment.background_mode = Environment.BG_SKY
	sky_material = ProceduralSkyMaterial.new()
	sky_material.sky_top_color = Color(.15,.30,.48)
	sky_material.sky_horizon_color = Color(.65,.76,.86)
	sky_material.ground_bottom_color = Color(.12,.15,.18)
	sky_material.ground_horizon_color = Color(.48,.55,.60)
	var sky := Sky.new()
	sky.process_mode = Sky.PROCESS_MODE_REALTIME
	sky.sky_material = sky_material
	environment.sky = sky
	environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	environment.ambient_light_color = Color(.40,.48,.60)
	environment.ambient_light_energy = .72
	environment.fog_enabled = true
	environment.fog_light_color = Color(.42,.54,.66)
	environment.fog_density = .01
	if driver != "opengl3":
		environment.ssao_enabled = quality > 0
		environment.glow_enabled = quality > 0
		# Volumetric fog caused large block artifacts on some older GPUs.
		# Use depth fog consistently until validated on physical hardware.
		environment.volumetric_fog_enabled = false
	var world_env := WorldEnvironment.new()
	world_env.environment = environment
	add_child(world_env)
	sun = DirectionalLight3D.new()
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 80
	sun.directional_shadow_mode = DirectionalLight3D.SHADOW_PARALLEL_4_SPLITS
	sun.light_color = Color(1,.88,.70)
	add_child(sun)
	# Local house lights supplement emissive original model windows.
	if scene_id == 2:
		for z in range(-24, 25, 6):
			for side in [-1,1]:
				var lamp := OmniLight3D.new()
				lamp.position = Vector3(side*3.4,2.0,z)
				lamp.light_color = Color(1.0,.55,.20)
				lamp.omni_range = 7.0
				lamp.light_energy = 0
				lamp.shadow_enabled = quality == 2 and z % 12 == 0
				add_child(lamp)
				lights.append(lamp)
	if scene_id == 1:
		firefly = OmniLight3D.new()
		firefly.light_color = Color(1.0,.72,.22)
		firefly.light_energy = 3.2
		firefly.omni_range = 9
		firefly.shadow_enabled = quality == 2
		add_child(firefly)
	if scene_id == 3:
		# Emergency lamps at each quiet lab entrance.
		for side in [-1,1]:
			for k in range(3):
				var lamp := OmniLight3D.new()
				lamp.position = Vector3(side*(9.1+(k%2)*1.1-4.18),2.8,-22.0+15*k)
				lamp.light_color = Color(1.0,.53,.19)
				lamp.omni_range = 5.5
				lamp.shadow_enabled = quality == 2
				add_child(lamp)
				lights.append(lamp)
	if scene_id == 0 or scene_id == 3:
		snow_fx = GPUParticles3D.new()
		snow_fx.amount = [450,1200,2400][quality]
		snow_fx.lifetime = 5
		snow_fx.visibility_aabb = AABB(Vector3(-20,-10,-20),Vector3(40,30,40))
		var pm := ParticleProcessMaterial.new()
		pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_BOX
		pm.emission_box_extents = Vector3(15,6,15)
		pm.gravity = Vector3(.25,-.6,.08)
		pm.initial_velocity_min = .1
		pm.initial_velocity_max = .5
		pm.direction = Vector3(0,-1,0)
		pm.scale_min = .38
		pm.scale_max = .95
		snow_fx.process_material = pm
		# Small solid geometry avoids opaque billboard squares.
		var flake := SphereMesh.new()
		flake.radius = .037
		flake.height = .074
		flake.radial_segments = 4
		flake.rings = 2
		var flake_mat := StandardMaterial3D.new()
		flake_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		flake_mat.albedo_color = Color(.85,.93,1)
		flake.material = flake_mat
		snow_fx.draw_pass_1 = flake
		add_child(snow_fx)
func build_hud() -> void:
	var canvas := CanvasLayer.new()
	add_child(canvas)
	var panel := PanelContainer.new()
	panel.position = Vector2(12,12)
	var style := StyleBoxFlat.new()
	style.bg_color = Color(.025,.043,.065,.87)
	style.content_margin_left = 12
	style.content_margin_right = 12
	style.content_margin_top = 8
	style.content_margin_bottom = 8
	panel.add_theme_stylebox_override("panel",style)
	canvas.add_child(panel)
	var list := VBoxContainer.new()
	panel.add_child(list)
	hud = Label.new()
	hud.add_theme_font_size_override("font_size",16)
	list.add_child(hud)
	telemetry = Label.new()
	telemetry.add_theme_font_size_override("font_size",13)
	list.add_child(telemetry)
func animate(p: float) -> void:
	var a := PI*p
	var eye: Vector3
	var target: Vector3
	var direction: Vector3
	var sky_color: Color
	var day: float
	var night: float = 0.0
	if scene_id == 0:
		eye = Vector3(-13+25*p,4.5+7.5*sin(a*.84),-25+32*p)
		target = Vector3(0,9,13)
		direction = Vector3(-.62,.53,-.44)
		sky_color = Color(.34,.47,.62)
		day = .85
		night = .18
		environment.fog_density = .012
		if snow_fx: snow_fx.position = eye + Vector3(0,5,0)
	elif scene_id == 1:
		eye = Vector3(2*sin((-25+48*p)*.10),2.2+.5*sin(a),-25+48*p)
		target = eye+Vector3(1.3,.6,9)
		direction = Vector3(-.78,.34,.42)
		sky_color = Color(.42,.54,.62)
		day = 1.15
		environment.fog_density = .018
	elif scene_id == 2:
		eye = Vector3(.8+1.5*sin(a),4.2+3.5*sin(a),-29+53*p)
		target = Vector3(-1.5,2.9,eye.z+11)
		direction = Vector3(-1,.70-.67*p,-.35)
		sky_color = Color(.45-.34*p,.50-.39*p,.66-.42*p)
		day = 1.06-.88*p
		night = clampf((p-.21)*1.55,0,1)
		environment.fog_density = .008
	elif scene_id == 3:
		eye = Vector3(1.5*sin(a*1.7),2.6+1.5*sin(a),-34+57*p)
		target = Vector3(2*sin(a*2),2.7,eye.z+10)
		direction = Vector3(-.58,.30,-.45)
		sky_color = Color(.16,.23,.34)
		day = .52
		night = .65
		environment.fog_density = .022
		if snow_fx: snow_fx.position = eye + Vector3(0,5,0)
	else:
		eye = Vector3(30*cos(a),12+8*sin(a),-26-10*sin(a))
		target = Vector3(0,10,0)
		direction = Vector3(-.52,.76,-.35)
		sky_color = Color(.10,.15,.23)
		day = 1.15
		environment.fog_density = .003
	camera.position = eye
	camera.look_at(target)
	sun.look_at_from_position(direction.normalized()*10,Vector3.ZERO)
	sun.light_energy = day*1.35
	sun.light_color = Color(1,.93-.30*night,.78-.34*night)
	sky_material.sky_top_color = sky_color*.60
	sky_material.sky_horizon_color = sky_color.lerp(Color(.95,.40,.17),night*.3)
	environment.fog_light_color = sky_color
	environment.ambient_light_energy = .30+.50*day
	material.set_shader_parameter("clock",p*25)
	material.set_shader_parameter("snow",1.0 if scene_id == 0 or scene_id == 3 else 0.0)
	material.set_shader_parameter("night",night)
	for lamp in lights: lamp.light_energy = 2.0*night
	if firefly: firefly.position = Vector3(1.4*sin(p*10.6814),3.1+.6*sin(p*14.4513),-17+39*p)
func capture_frame(suffix: String) -> void:
	await RenderingServer.frame_post_draw
	var image := get_viewport().get_texture().get_image()
	if image == null or image.is_empty() or image.save_png(str(args.get("out",""))+suffix) != OK:
		fail("Diagnostic frame capture failed")
func _process(_delta: float) -> void:
	if failed or start_ticks == 0: return
	if Input.is_key_pressed(KEY_ESCAPE):
		fail("Benchmark cancelled")
		return
	var now := Time.get_ticks_usec()
	var elapsed := (now-start_ticks)*.000001
	var ms := (now-previous_ticks)*.001
	previous_ticks = now
	if measurement_ticks < 0 and elapsed >= warmup:
		measurement_ticks = now
		var marker := FileAccess.open(str(args.get("out",""))+".measuring",FileAccess.WRITE)
		if marker: marker.store_string("measuring")
	var p := clampf((now-measurement_ticks)*.000001/duration,0,1) if measurement_ticks >= 0 else clampf(elapsed/warmup,0,1)
	# Diagnostic mode must actually render several camera positions even on slow CI software GL.
	if measurement_ticks >= 0 and args.get("smoke","0") == "1":
		p = minf(p,float(frames.size())/5.0)
	animate(p)
	if measurement_ticks >= 0 and now > measurement_ticks and ms > 0:
		frames.append(ms)
		max_draw_calls = maxi(max_draw_calls, RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME))
	if args.get("smoke","0") == "1" and measurement_ticks >= 0 and p >= .45 and not captured_mid:
		captured_mid = true
		capture_frame(".mid.png")
	if now-last_hud>250000:
		last_hud=now
		hud.text = "%s  |  %s  |  %s\n%.1f FPS   %.2f ms  •  %s %d%%" % [TITLES[scene_id],driver,["LOW","MEDIUM","HIGH"][quality],1000/maxf(ms,.01),ms,"TEST" if measurement_ticks>=0 else "WARMUP",int(p*100)]
		var tail := ""
		for i in range(maxi(0,frames.size()-32),frames.size()):
			tail += "#" if frames[i]>33.3 else "+" if frames[i]>16.7 else "."
		hud.text += "\nFrame pacing: "+tail
		var path := str(args.get("out",""))+".telemetry"
		telemetry.text = FileAccess.get_file_as_string(path) if FileAccess.file_exists(path) else "Hardware telemetry awaiting sampler"
	if measurement_ticks>=0 and p>=1:
		set_process(false)
		var out := FileAccess.open(str(args.get("out","")),FileAccess.WRITE)
		if out == null or frames.is_empty():
			fail("Cannot save measured frame times")
			return
		out.store_line(driver)
		out.store_line(RenderingServer.get_video_adapter_name())
		out.store_line(RenderingServer.get_current_rendering_method())
		out.store_line(str(max_draw_calls))
		out.store_line(str(DisplayServer.window_get_vsync_mode()))
		for value in frames: out.store_line(str(value))
		out.close()
		# Capture only diagnostic runs, after timing has stopped.
		if args.get("smoke", "0") == "1":
			await capture_frame(".png")
		if not failed: get_tree().quit(0)
