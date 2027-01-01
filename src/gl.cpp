// SPDX-License-Identifier: GPL-2.0-or-later
#include "core.hpp"
#include "sdl.hpp"
#include "shader_text.hpp"
#include <cstddef>
#include <iostream>
#include <cctype>
#include <fstream>
#ifdef _WIN32
#define GLAPI __stdcall
#else
#define GLAPI
#endif
namespace {
using GLuint=unsigned;using GLenum=unsigned;using GLint=int;using GLsizei=int;using GLboolean=unsigned char;using GLsizeiptr=std::ptrdiff_t;using GLbitfield=unsigned;
#define GLPROCS(X) \
 X(const unsigned char*,GetString,(GLenum)) X(GLenum,GetError,()) X(void,GetIntegerv,(GLenum,GLint*)) \
 X(void,GenVertexArrays,(GLsizei,GLuint*)) X(void,BindVertexArray,(GLuint)) X(void,DeleteVertexArrays,(GLsizei,const GLuint*)) \
 X(void,GenBuffers,(GLsizei,GLuint*)) X(void,BindBuffer,(GLenum,GLuint)) X(void,BufferData,(GLenum,GLsizeiptr,const void*,GLenum)) X(void,DeleteBuffers,(GLsizei,const GLuint*)) \
 X(void,EnableVertexAttribArray,(GLuint)) X(void,VertexAttribPointer,(GLuint,GLint,GLenum,GLboolean,GLsizei,const void*)) \
 X(GLuint,CreateShader,(GLenum)) X(void,ShaderSource,(GLuint,GLsizei,const char* const*,const GLint*)) X(void,CompileShader,(GLuint)) X(void,GetShaderiv,(GLuint,GLenum,GLint*)) X(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei*,char*)) X(void,DeleteShader,(GLuint)) \
 X(GLuint,CreateProgram,()) X(void,AttachShader,(GLuint,GLuint)) X(void,LinkProgram,(GLuint)) X(void,GetProgramiv,(GLuint,GLenum,GLint*)) X(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei*,char*)) X(void,DeleteProgram,(GLuint)) X(void,UseProgram,(GLuint)) X(GLint,GetUniformLocation,(GLuint,const char*)) X(void,Uniform4fv,(GLint,GLsizei,const float*)) \
 X(void,Enable,(GLenum)) X(void,Disable,(GLenum)) X(void,Viewport,(GLint,GLint,GLsizei,GLsizei)) X(void,ClearColor,(float,float,float,float)) X(void,Clear,(GLbitfield)) X(void,DrawElements,(GLenum,GLsizei,GLenum,const void*)) X(void,Finish,()) X(void,ReadPixels,(GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,void*)) X(void,PixelStorei,(GLenum,GLint))
class GL final:public Renderer{
 SDL_Window* window;SDL_GLContext ctx{};GLuint vao{},vb{},ib{},program{};GLint location=-1;std::filesystem::path capture;std::vector<Range> draws;
#define DECL(R,N,A) R (GLAPI *N) A =nullptr;
 GLPROCS(DECL)
#undef DECL
 void check(const char* place){GLenum err=GetError();if(err)throw std::runtime_error(std::string(place)+" GL error "+std::to_string(err));}
 std::string string(GLenum id){auto s=GetString(id);return s?reinterpret_cast<const char*>(s):"unknown";}
 GLuint shader(GLenum type,const char* src){GLuint sh=CreateShader(type);ShaderSource(sh,1,&src,nullptr);CompileShader(sh);GLint status;GetShaderiv(sh,0x8b81,&status);if(!status){char err[4096]{};GetShaderInfoLog(sh,sizeof(err),nullptr,err);DeleteShader(sh);throw std::runtime_error(err);}return sh;}
public:
 GL(SDL_Window* w,const Options& o,const World& world):window(w),draws(world.draws){
 ctx=SDL_GL_CreateContext(window);if(!ctx)throw std::runtime_error(SDL_GetError());
 try{
#define LOAD(R,N,A) N=reinterpret_cast<decltype(N)>(SDL_GL_GetProcAddress("gl" #N));if(!N)throw std::runtime_error("Missing GL procedure gl" #N);
 GLPROCS(LOAD)
#undef LOAD
 GLint major=0,minor=0;GetIntegerv(0x821b,&major);GetIntegerv(0x821c,&minor);if(major<3||(major==3&&minor<3))throw std::runtime_error("Native OpenGL 3.3 required");
 info.adapter=string(0x1f01);info.driver=string(0x1f00)+" / "+string(0x1f02);
 std::string lower=info.adapter;for(char& c:lower)c=char(std::tolower(static_cast<unsigned char>(c)));
 info.software=lower.find("llvmpipe")!=std::string::npos||lower.find("softpipe")!=std::string::npos||lower.find("software")!=std::string::npos||lower.find("swiftshader")!=std::string::npos||lower.find("gdi generic")!=std::string::npos;
 SDL_GL_SetSwapInterval(0);info.uncapped=SDL_GL_GetSwapInterval()==0;
 SDL_GL_GetDrawableSize(window,&info.width,&info.height);if(info.width!=o.width||info.height!=o.height)throw std::runtime_error("Drawable resolution differs from requested resolution");
 GLuint vs=shader(0x8b31,gl_vertex),fs=0;try{fs=shader(0x8b30,gl_fragment);}catch(...){DeleteShader(vs);throw;}
 program=CreateProgram();AttachShader(program,vs);AttachShader(program,fs);LinkProgram(program);DeleteShader(vs);DeleteShader(fs);GLint ok;GetProgramiv(program,0x8b82,&ok);if(!ok){char err[4096]{};GetProgramInfoLog(program,sizeof(err),nullptr,err);throw std::runtime_error(err);}
 location=GetUniformLocation(program,"c[0]");if(location<0)throw std::runtime_error("Frame uniforms unavailable");
 GenVertexArrays(1,&vao);BindVertexArray(vao);GenBuffers(1,&vb);BindBuffer(0x8892,vb);BufferData(0x8892,world.vertices.size()*sizeof(Vertex),world.vertices.data(),0x88e4);
 GenBuffers(1,&ib);BindBuffer(0x8893,ib);BufferData(0x8893,world.indices.size()*sizeof(uint32_t),world.indices.data(),0x88e4);
 EnableVertexAttribArray(0);VertexAttribPointer(0,3,0x1406,0,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,p)));
 EnableVertexAttribArray(1);VertexAttribPointer(1,3,0x1406,0,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,n)));
 EnableVertexAttribArray(2);VertexAttribPointer(2,4,0x1406,0,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,r)));
 Enable(0x0b71);Disable(0x0b44);Disable(0x8db9);Disable(0x0bd0);Viewport(0,0,info.width,info.height);UseProgram(program);check("Initialize");
 }catch(...){cleanup();throw;}
 }
 void cleanup(){if(!ctx)return;if(program&&DeleteProgram)DeleteProgram(program);if(vb&&DeleteBuffers)DeleteBuffers(1,&vb);if(ib&&DeleteBuffers)DeleteBuffers(1,&ib);if(vao&&DeleteVertexArrays)DeleteVertexArrays(1,&vao);SDL_GL_DeleteContext(ctx);ctx=nullptr;}
 ~GL()override{cleanup();}
 void render(const Frame& f)override{
 ClearColor(f.data[20],f.data[21],f.data[22],1.f);Clear(0x4000|0x0100);Uniform4fv(location,8,f.data.data());
 for(const auto& r:draws)DrawElements(4,int(r.count),0x1405,reinterpret_cast<void*>(static_cast<uintptr_t>(r.first)*sizeof(uint32_t)));
 if(!capture.empty()){
  std::vector<unsigned char> pixels(size_t(info.width)*info.height*3);PixelStorei(0x0d05,1);ReadPixels(0,0,info.width,info.height,0x1907,0x1401,pixels.data());
  std::ofstream out(capture,std::ios::binary);out<<"P6\n"<<info.width<<" "<<info.height<<"\n255\n";for(int y=info.height-1;y>=0;y--)out.write(reinterpret_cast<const char*>(pixels.data()+size_t(y)*info.width*3),info.width*3);if(!out)throw std::runtime_error("Could not write capture");capture.clear();
 }
 SDL_GL_SwapWindow(window);check("Frame");
 }
 void capture_next(const std::filesystem::path& p)override{capture=p;}
 void finish()override{Finish();check("Finish");}
};
}
std::unique_ptr<Renderer> make_gl(void* w,const Options& o,const World& world){return std::make_unique<GL>(static_cast<SDL_Window*>(w),o,world);}
