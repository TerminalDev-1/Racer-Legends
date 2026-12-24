#pragma once
// OpenGL 3.3, looked up in the graphics driver by hand.
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <GL/glcorearb.h>
// Left behind by the Windows headers.
#undef near
#undef far

#define GL_FUNCTIONS(F)                                                                                                                                                           \
  F(ActiveTexture, ACTIVETEXTURE)                                                                                                                                                 \
  F(AttachShader, ATTACHSHADER)                                                                                                                                                   \
  F(BindAttribLocation, BINDATTRIBLOCATION)                                                                                                                                       \
  F(BindBuffer, BINDBUFFER) F(BindBufferBase, BINDBUFFERBASE) F(BindFramebuffer, BINDFRAMEBUFFER) F(BindRenderbuffer, BINDRENDERBUFFER) F(BindTexture, BINDTEXTURE)               \
      F(BindVertexArray, BINDVERTEXARRAY) F(BlendFuncSeparate, BLENDFUNCSEPARATE) F(BlitFramebuffer, BLITFRAMEBUFFER) F(BufferData, BUFFERDATA) F(BufferSubData, BUFFERSUBDATA)   \
          F(CheckFramebufferStatus, CHECKFRAMEBUFFERSTATUS) F(Clear, CLEAR) F(ClearColor, CLEARCOLOR) F(ColorMask, COLORMASK) F(CompileShader, COMPILESHADER)                     \
              F(CreateProgram, CREATEPROGRAM) F(CreateShader, CREATESHADER) F(CullFace, CULLFACE) F(DeleteBuffers, DELETEBUFFERS) F(DeleteFramebuffers, DELETEFRAMEBUFFERS)       \
                  F(DeleteProgram, DELETEPROGRAM) F(DeleteQueries, DELETEQUERIES) F(DeleteRenderbuffers, DELETERENDERBUFFERS) F(DeleteShader, DELETESHADER)                       \
                      F(DeleteTextures, DELETETEXTURES) F(DeleteVertexArrays, DELETEVERTEXARRAYS) F(DepthFunc, DEPTHFUNC) F(DepthMask, DEPTHMASK) F(Disable, DISABLE)             \
                          F(DrawArrays, DRAWARRAYS) F(DrawArraysInstanced, DRAWARRAYSINSTANCED) F(DrawBuffers, DRAWBUFFERS) F(DrawElements, DRAWELEMENTS)                         \
                              F(DrawElementsInstanced, DRAWELEMENTSINSTANCED) F(BeginQuery, BEGINQUERY) F(EndQuery, ENDQUERY) F(GetQueryObjectui64v, GETQUERYOBJECTUI64V)         \
                                  F(GetQueryObjectiv, GETQUERYOBJECTIV) F(GenQueries, GENQUERIES) F(Enable, ENABLE) F(EnableVertexAttribArray, ENABLEVERTEXATTRIBARRAY)           \
                                      F(Finish, FINISH) F(FramebufferRenderbuffer, FRAMEBUFFERRENDERBUFFER) F(FramebufferTexture2D, FRAMEBUFFERTEXTURE2D)                         \
                                          F(FramebufferTextureLayer, FRAMEBUFFERTEXTURELAYER) F(GenBuffers, GENBUFFERS) F(GenFramebuffers, GENFRAMEBUFFERS)                       \
                                              F(GenRenderbuffers, GENRENDERBUFFERS) F(GenTextures, GENTEXTURES) F(GenVertexArrays, GENVERTEXARRAYS)                               \
                                                  F(GenerateMipmap, GENERATEMIPMAP) F(GetError, GETERROR) F(GetFloatv, GETFLOATV) F(GetProgramInfoLog, GETPROGRAMINFOLOG)         \
                                                      F(GetProgramiv, GETPROGRAMIV) F(GetShaderInfoLog, GETSHADERINFOLOG) F(GetShaderiv, GETSHADERIV)                             \
                                                          F(GetShaderSource, GETSHADERSOURCE) F(GetIntegerv, GETINTEGERV) F(GetStringi, GETSTRINGI) F(GetString, GETSTRING)       \
                                                              F(GetUniformBlockIndex, GETUNIFORMBLOCKINDEX) F(GetUniformLocation, GETUNIFORMLOCATION) F(LinkProgram, LINKPROGRAM) \
                                                                  F(PixelStorei, PIXELSTOREI) F(PolygonOffset, POLYGONOFFSET) F(ReadBuffer, READBUFFER) F(ReadPixels, READPIXELS) \
                                                                      F(RenderbufferStorageMultisample, RENDERBUFFERSTORAGEMULTISAMPLE) F(Scissor, SCISSOR)                       \
                                                                          F(ShaderSource, SHADERSOURCE) F(TexImage2D, TEXIMAGE2D) F(TexImage3D, TEXIMAGE3D)                       \
                                                                              F(TexParameterf, TEXPARAMETERF) F(TexParameterfv, TEXPARAMETERFV) F(TexParameteri, TEXPARAMETERI)   \
                                                                                  F(TexSubImage2D, TEXSUBIMAGE2D) F(Uniform1f, UNIFORM1F) F(Uniform1i, UNIFORM1I)                 \
                                                                                      F(Uniform2f, UNIFORM2F) F(Uniform3f, UNIFORM3F) F(Uniform4f, UNIFORM4F)                     \
                                                                                          F(Uniform4fv, UNIFORM4FV) F(FrontFace, FRONTFACE)                                       \
                                                                                              F(UniformBlockBinding, UNIFORMBLOCKBINDING) F(UniformMatrix4fv, UNIFORMMATRIX4FV)   \
                                                                                                  F(UseProgram, USEPROGRAM) F(VertexAttrib3f, VERTEXATTRIB3F)                     \
                                                                                                      F(VertexAttribDivisor, VERTEXATTRIBDIVISOR)                                 \
                                                                                                          F(VertexAttribPointer, VERTEXATTRIBPOINTER) F(Viewport, VIEWPORT)
#define F(name, upper) extern PFNGL##upper##PROC gl##name;
GL_FUNCTIONS(F)
#undef F
// Fills in all of the above. Names what is missing when it returns false.
bool loadGL(void* (*find)(const char*));
