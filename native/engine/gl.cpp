#include "gl.hpp"
#include <cstdio>

#define F(name, upper) PFNGL##upper##PROC gl##name;
GL_FUNCTIONS(F)
#undef F
bool loadGL(void* (*find)(const char*)) {
  bool all = true;
#define F(name, upper) \
  if (!(gl##name = reinterpret_cast<PFNGL##upper##PROC>(find("gl" #name)))) std::fprintf(stderr, "OpenGL has no gl%s\n", #name), all = false;
  GL_FUNCTIONS(F)
#undef F
  // As many threads for shaders as the driver likes, where it has any.
  for (const char* name : {"glMaxShaderCompilerThreadsKHR", "glMaxShaderCompilerThreadsARB"})
    if (const auto threads = reinterpret_cast<void(APIENTRY*)(GLuint)>(find(name))) {
      threads(~0u);
      break;
    }
  return all;
}
