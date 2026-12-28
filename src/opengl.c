#include "third_party/gl_core/gl_core_3_1.h"
#include <SDL.h>
#include <stdio.h>
#include <stdbool.h>
#include "types.h"
#include "util.h"
#include "glsl_shader.h"
#include "config.h"
#include "gl_world.h"

#define CODE(...) #__VA_ARGS__

static SDL_Window *g_window;
static uint8 *g_screen_buffer;
static size_t g_screen_buffer_size;
static int g_draw_width, g_draw_height;
static unsigned int g_program, g_VAO;
static GlTextureWithSize g_texture;
static GlslShader *g_glsl_shader;

static void GL_APIENTRY MessageCallback(GLenum source,
                GLenum type,
                GLuint id,
                GLenum severity,
                GLsizei length,
                const GLchar *message,
                const void *userParam) {
  if (type == GL_DEBUG_TYPE_OTHER)
    return;

  fprintf(stderr, "GL CALLBACK: %s type = 0x%x, severity = 0x%x, message = %s\n",
          (type == GL_DEBUG_TYPE_ERROR ? "** GL ERROR **" : ""),
          type, severity, message);
  if (type == GL_DEBUG_TYPE_ERROR)
    Die("OpenGL error!\n");
}

static GLuint world_program, world_fbo, world_source, world_overlay, world_light;
static int source_width, source_height, overlay_width, overlay_height;

bool GlWorldReady(void) {
  return world_program != 0;
}

static void WorldInit(GLuint vs) {
  const char *code = "#version 330 core\n" CODE(
    out vec4 result;
    uniform sampler2D sourceImage, overlayImage;
    uniform usampler2D lights;
    uniform vec4 crop;
    uniform ivec4 grid;
    uniform ivec3 ambient;
    uniform int scanline;

    ivec4 pixel(ivec2 p) {
      return ivec4(texelFetch(sourceImage, clamp(p, ivec2(0), textureSize(sourceImage, 0) - 1), 0) * 255.0 + 0.5);
    }
    ivec4 blend(ivec4 a, ivec4 b, int w) {
      return (a * (256 - w) + b * w) >> 8;
    }
    ivec2 lightAt(ivec2 p) {
      return ivec2(texelFetch(lights, p, 0).rg);
    }
    ivec2 column(ivec2 p, int f) {
      return (lightAt(p) * (4096 - f) + lightAt(p + ivec2(0, 1)) * f) >> 12;
    }
    void main() {
      ivec2 p = ivec2(gl_FragCoord.xy);
      vec4 hud = texelFetch(overlayImage, p, 0);
      if (ivec4(hud * 255.0 + 0.5) != ivec4(1)) {
        result = hud;
        return;
      }
      ivec2 dst = ivec2(p.x, scanline > 0 ? p.y / 2 : p.y);
      vec2 pos = crop.xy + (vec2(dst) + 0.5) * crop.zw - 0.5;
      ivec2 base = ivec2(floor(pos));
      ivec2 w = ivec2(clamp((fract(pos) - 0.5) / crop.zw + 0.5, 0.0, 1.0) * 256.0);
      ivec4 a = blend(pixel(base), pixel(base + ivec2(1, 0)), w.x);
      ivec4 b = blend(pixel(base + ivec2(0, 1)), pixel(base + ivec2(1, 1)), w.x);
      ivec4 c = blend(a, b, w.y);
      if (scanline > 0 && (p.y & 1) != 0) c.rgb = (c.rgb * scanline) >> 8;
      if (ambient != ivec3(256)) {
        ivec2 q = grid.xy + p * grid.zw;
        ivec2 cell = q >> 12, f = q & 4095;
        ivec2 light = (column(cell, f.y) * (4096 - f.x) + column(cell + ivec2(1, 0), f.y) * f.x) >> 12;
        ivec3 tint = ambient + (((256 - ambient) * light.x) >> 8);
        tint.g += ((170 - tint.g) * light.y) >> 9;
        tint.b += ((256 - tint.b) * light.y) >> 8;
        tint += ((256 - tint) * c.a) >> 8;
        c.rgb = (c.rgb * tint) >> 8;
      }
      result = vec4(vec3(c.rgb) / 255.0, 1.0);
    }
  );
  GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
  glShaderSource(fs, 1, &code, NULL);
  glCompileShader(fs);
  GLint ok;
  char log[1024];
  glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    glGetShaderInfoLog(fs, sizeof(log), NULL, log);
    fprintf(stderr, "World shader compilation failed: %s\n", log);
    glDeleteShader(fs);
    return;
  }
  world_program = glCreateProgram();
  glAttachShader(world_program, vs);
  glAttachShader(world_program, fs);
  glLinkProgram(world_program);
  glDeleteShader(fs);
  glGetProgramiv(world_program, GL_LINK_STATUS, &ok);
  if (!ok) {
    glGetProgramInfoLog(world_program, sizeof(log), NULL, log);
    fprintf(stderr, "World shader link failed: %s\n", log);
    glDeleteProgram(world_program);
    world_program = 0;
    return;
  }
  glGenFramebuffers(1, &world_fbo);
  glGenTextures(1, &world_source);
  glGenTextures(1, &world_overlay);
  glGenTextures(1, &world_light);
  glBindTexture(GL_TEXTURE_2D, world_light);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16UI, kWorldLightWidth, kWorldLightHeight, 0, GL_RG_INTEGER, GL_UNSIGNED_SHORT, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  fprintf(stderr, "Biome OpenGL compositor: %s\n", glGetString(GL_RENDERER));
}

static void WorldTexture(GLuint id, int w, int h, int *old_w, int *old_h) {
  glBindTexture(GL_TEXTURE_2D, id);
  if (*old_w == w && *old_h == h) return;
  *old_w = w;
  *old_h = h;
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_BGRA, GL_UNSIGNED_BYTE, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

static bool world_composed;
void GlWorldCompose(const GlWorld *v, bool capture) {
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, g_texture.gl_texture);
  if (g_texture.width != g_draw_width || g_texture.height != g_draw_height) {
    g_texture.width = g_draw_width;
    g_texture.height = g_draw_height;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, g_draw_width, g_draw_height, 0, GL_BGRA, GL_UNSIGNED_BYTE, NULL);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, world_fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_texture.gl_texture, 0);
  // Keep the allocation stable as the camera moves. Upload only drawn rows.
  WorldTexture(world_source, v->width, v->height + 2 * v->margin, &source_width, &source_height);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, v->margin, v->width, v->height, GL_BGRA, GL_UNSIGNED_BYTE, v->pixels);
  if (v->above)
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, v->margin - v->above, v->width, v->above, GL_BGRA, GL_UNSIGNED_BYTE, v->top);
  if (v->below)
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, v->margin + v->height, v->width, v->below, GL_BGRA, GL_UNSIGNED_BYTE, v->bottom);
  glActiveTexture(GL_TEXTURE1);
  WorldTexture(world_overlay, g_draw_width, g_draw_height, &overlay_width, &overlay_height);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, g_draw_width, g_draw_height, GL_BGRA, GL_UNSIGNED_BYTE, g_screen_buffer);
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, world_light);
  if (v->cols) {
    uint16_t data[kWorldLightHeight * kWorldLightWidth * 2];
    for (int y = 0, i = 0; y < v->lines; y++)
      for (int x = 0; x < v->cols; x++) {
        data[i++] = v->warm[y * v->stride + x];
        data[i++] = v->cold[y * v->stride + x];
      }
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, v->cols, v->lines, GL_RG_INTEGER, GL_UNSIGNED_SHORT, data);
  }
  glUseProgram(world_program);
  glUniform1i(glGetUniformLocation(world_program, "sourceImage"), 0);
  glUniform1i(glGetUniformLocation(world_program, "overlayImage"), 1);
  glUniform1i(glGetUniformLocation(world_program, "lights"), 2);
  glUniform1i(glGetUniformLocation(world_program, "scanline"), v->scanline);
  glUniform4f(glGetUniformLocation(world_program, "crop"), v->left, v->y + v->margin, v->dx, v->dy);
  glUniform4i(glGetUniformLocation(world_program, "grid"), v->light_x, v->light_y, v->step_x, v->step_y);
  glUniform3i(glGetUniformLocation(world_program, "ambient"), v->ambient.r, v->ambient.g, v->ambient.b);
  glViewport(0, 0, g_draw_width, g_draw_height);
  glBindVertexArray(g_VAO);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  if (capture)
    glReadPixels(0, 0, g_draw_width, g_draw_height, GL_BGRA, GL_UNSIGNED_BYTE, g_screen_buffer);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glActiveTexture(GL_TEXTURE0);
  world_composed = true;
}

static bool OpenGLRenderer_Init(SDL_Window *window) {
  g_window = window;
  SDL_GLContext context = SDL_GL_CreateContext(window);
  if (!context) return false;

  SDL_GL_SetSwapInterval(1);
  if (!ogl_LoadFunctions() || !ogl_IsVersionGEQ(3, 3)) {
    SDL_GL_DeleteContext(context);
    return false;
  }

  if (kDebugFlag) {
    glEnable(GL_DEBUG_OUTPUT);
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    glDebugMessageCallback(MessageCallback, 0);
  }

  glGenTextures(1, &g_texture.gl_texture);

  static const float kVertices[] = {
    // positions          // texture coords
    -1.0f,  1.0f, 0.0f,   0.0f, 0.0f, // top left
    -1.0f, -1.0f, 0.0f,   0.0f, 1.0f, // bottom left
     1.0f,  1.0f, 0.0f,   1.0f, 0.0f, // top right
     1.0f, -1.0f, 0.0f,   1.0f, 1.0f,  // bottom right
  };

  // create a vertex buffer object
  unsigned int vbo;
  glGenBuffers(1, &vbo);

  // vertex array object
  glGenVertexArrays(1, &g_VAO);
  // 1. bind Vertex Array Object
  glBindVertexArray(g_VAO);
  // 2. copy our vertices array in a buffer for OpenGL to use
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof(kVertices), kVertices, GL_STATIC_DRAW);
  // position attribute
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)0);
  glEnableVertexAttribArray(0);
  // texture coord attribute
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);

  // vertex shader
  const GLchar *vs_code = "#version 330 core\n" CODE(
  layout(location = 0) in vec3 aPos;
  layout(location = 1) in vec2 aTexCoord;
  out vec2 TexCoord;
  void main(void) {
    gl_Position = vec4(aPos, 1.0);
    TexCoord = vec2(aTexCoord.x, aTexCoord.y);
  }
);

  unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
  glShaderSource(vs, 1, &vs_code, NULL);
  glCompileShader(vs);

  int success;
  char infolog[512];
  glGetShaderiv(vs, GL_COMPILE_STATUS, &success);
  if (!success) {
    glGetShaderInfoLog(vs, 512, NULL, infolog);
    printf("%s\n", infolog);
  }

  // fragment shader
  const GLchar *fs_code = "#version 330 core\n" CODE(
  out vec4 FragColor;
  in vec2 TexCoord;
  // texture samplers
  uniform sampler2D texture1;
  void main(void) {
    FragColor = texture(texture1, TexCoord);
  }
);

  unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
  glShaderSource(fs, 1, &fs_code, NULL);
  glCompileShader(fs);

  glGetShaderiv(fs, GL_COMPILE_STATUS, &success);
  if (!success) {
    glGetShaderInfoLog(fs, 512, NULL, infolog);
    printf("%s\n", infolog);
  }

  // create program
  int program = g_program = glCreateProgram();
  glAttachShader(program, vs);
  glAttachShader(program, fs);
  glLinkProgram(program);
  glGetProgramiv(program, GL_LINK_STATUS, &success);

  if (!success) {
    glGetProgramInfoLog(program, 512, NULL, infolog);
    printf("%s\n", infolog);
  }

  if (!success) {
    SDL_GL_DeleteContext(context);
    return false;
  }
  WorldInit(vs);
  glDeleteShader(vs);
  glDeleteShader(fs);
  if (g_config.shader)
    g_glsl_shader = GlslShader_CreateFromFile(g_config.shader);
  
  return true;
}

static void OpenGLRenderer_Destroy(void) {
  SDL_GL_DeleteContext(SDL_GL_GetCurrentContext());
  free(g_screen_buffer);
}

static void OpenGLRenderer_BeginDraw(int width, int height, uint8 **pixels, int *pitch) {
  int size = width * height;

  if (size > g_screen_buffer_size) {
    g_screen_buffer_size = size;
    free(g_screen_buffer);
    g_screen_buffer = (uint8*)malloc(size * 4);
  }

  g_draw_width = width;
  g_draw_height = height;
  *pixels = g_screen_buffer;
  *pitch = width * 4;
}

static void OpenGLRenderer_EndDraw(void) {
  int drawable_width, drawable_height;

  SDL_GL_GetDrawableSize(g_window, &drawable_width, &drawable_height);
  
  int viewport_width = drawable_width, viewport_height = drawable_height;

  if (!g_config.ignore_aspect_ratio) {
    if (viewport_width * g_draw_height < viewport_height * g_draw_width)
      viewport_height = viewport_width * g_draw_height / g_draw_width;  // limit height
    else
      viewport_width = viewport_height * g_draw_width / g_draw_height;  // limit width
  }

  int viewport_x = (drawable_width - viewport_width) >> 1;
  int viewport_y = (drawable_height - viewport_height) >> 1;

  glBindTexture(GL_TEXTURE_2D, g_texture.gl_texture);
  if (world_composed) {
    world_composed = false;
  } else if (g_draw_width == g_texture.width && g_draw_height == g_texture.height) {
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, g_draw_width, g_draw_height, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, g_screen_buffer);
  } else {
    g_texture.width = g_draw_width;
    g_texture.height = g_draw_height;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_draw_width, g_draw_height, 0, GL_BGRA, GL_UNSIGNED_INT_8_8_8_8_REV, g_screen_buffer);
  }

  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  if (g_glsl_shader == NULL) {
    glViewport(viewport_x, viewport_y, viewport_width, viewport_height);
    glUseProgram(g_program);
    int filter = g_config.linear_filtering ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glBindVertexArray(g_VAO);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  } else {
    GlslShader_Render(g_glsl_shader, &g_texture, viewport_x, viewport_y, viewport_width, viewport_height);
  }

  SDL_GL_SwapWindow(g_window);
}


static const struct RendererFuncs kOpenGLRendererFuncs = {
  &OpenGLRenderer_Init,
  &OpenGLRenderer_Destroy,
  &OpenGLRenderer_BeginDraw,
  &OpenGLRenderer_EndDraw,
};

void OpenGLRenderer_Create(struct RendererFuncs *funcs) {
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
  *funcs = kOpenGLRendererFuncs;
}

