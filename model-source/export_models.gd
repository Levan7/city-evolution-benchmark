# SPDX-License-Identifier: GPL-2.0-or-later
extends SceneTree
func _initialize():
	var models=load("res://scripts/models.gd").new()
	var variants:Array[Vector2i]=[]
	for id in [4,5,6,10,12,17,18,19,22,24,26,36,37,38,39,40,43,44,45,49,52,57,62,64,65,66,67,68,69,70,74,75,76,79,82,86,88,89,90,91,92,93,94,101,102,103,104,106,107,108,109,110,111,113,114,115,116,301,300,303,304,305,314,315]:
		variants.append(Vector2i(id,0))
	for mask in [5,10,15]:
		variants.append(Vector2i(11,mask))
	variants.append(Vector2i(47,5))
	var out=OS.get_cmdline_user_args()
	var f=FileAccess.open(out[0] if out.size() else "../assets/models.cebm",FileAccess.WRITE)
	assert(f!=null)
	f.store_buffer("CEBM0001".to_ascii_buffer())
	f.store_32(variants.size())
	for key in variants:
		var mesh:ArrayMesh=models.get_mesh(key.x,key.y)
		var a=mesh.surface_get_arrays(0)
		var v:PackedVector3Array=a[Mesh.ARRAY_VERTEX]
		var n:PackedVector3Array=a[Mesh.ARRAY_NORMAL]
		var uv:PackedVector2Array=a[Mesh.ARRAY_TEX_UV]
		var uv2:PackedVector2Array=a[Mesh.ARRAY_TEX_UV2]
		var ix:PackedInt32Array=a[Mesh.ARRAY_INDEX]
		assert(v.size()>0 and n.size()==v.size() and ix.size()%3==0 and ix.size()>0)
		f.store_32(key.x)
		f.store_32(key.y)
		f.store_32(v.size())
		f.store_32(ix.size())
		for i in v.size():
			for x in [v[i].x,v[i].y,v[i].z,n[i].x,n[i].y,n[i].z,uv[i].x,uv[i].y,uv2[i].x,uv2[i].y]:
				f.store_float(x)
		for i in ix:f.store_32(i)
	f.close()
	print("Exported ",variants.size()," City Evolution meshes")
	quit()
