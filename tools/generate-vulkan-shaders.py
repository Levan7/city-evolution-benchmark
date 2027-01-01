#!/usr/bin/env python3
"""Derive native Vulkan GLSL from shared native OpenGL GLSL."""
import re
from pathlib import Path
root = Path(__file__).resolve().parent.parent
text = (root / 'src/shader_text.hpp').read_text()
for stage in ('vertex', 'fragment'):
    s = re.search(r'gl_'+stage+r'=R"\((.*?)\)";', text, re.S).group(1).strip()
    s = s.replace('#version 330 core','#version 450').replace('uniform vec4 c[8];','layout(push_constant) uniform Frame { vec4 c[8]; };')
    if stage == 'vertex':
        s=s.replace('out vec3 wp; out vec3 wn; out vec4 pigment;', 'layout(location=0) out vec3 wp; layout(location=1) out vec3 wn; layout(location=2) out vec4 pigment;').replace('vec4(p.xy,p.z*2.0-p.w,p.w)','vec4(p.x,-p.y,p.z,p.w)')
    else:
        s=s.replace('in vec3 wp; in vec3 wn; in vec4 pigment; out vec4 outColor;', 'layout(location=0) in vec3 wp; layout(location=1) in vec3 wn; layout(location=2) in vec4 pigment; layout(location=0) out vec4 outColor;')
    (root / 'shaders' / ('city.vert' if stage=='vertex' else 'city.frag')).write_text(s+'\n')
