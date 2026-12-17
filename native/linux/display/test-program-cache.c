/* Host test. Exercise the production file format and cache decisions without a GPU. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <limits.h>

typedef unsigned int GLenum, GLuint;
typedef int GLint, GLsizei;
typedef struct { char *converted; } shader_t;
typedef struct {
    unsigned char bindings_key[32];
    int skip_cache, linked, attach_size;
    shader_t *last_vert, *last_frag;
} program_t;
static struct { int prgbinary, prgbin_n; } hardext = {1, 1};
enum { GL_NO_ERROR, GL_TRUE, GL_VENDOR, GL_RENDERER, GL_VERSION,
       GL_LINK_STATUS, GL_PROGRAM_BINARY_LENGTH_OES, GL_FALSE = 0 };
static char *version = "driver-one";
static const char *device = "Mali-G31";
static int attempts, reject, available = 5;
static const char *identify(GLenum param) {
    return param == GL_VERSION ? version : param == GL_RENDERER ? device : "ARM";
}
static void query(GLuint id, GLenum param, GLint *out) {
    assert(id == 1);
    *out = param == GL_LINK_STATUS ? !reject : available;
}
static void load(GLuint id, GLenum format, const void *bytes, GLsizei size) {
    assert(id == 1 && format == 42 && size == 5 && !memcmp(bytes, "hello", 5));
    attempts++;
}
static void save(GLuint id, GLsizei max, GLsizei *size, GLenum *format, void *bytes) {
    assert(id == 1 && max == 5);
    *size = 5;
    *format = 42;
    memcpy(bytes, "hello", 5);
}
static GLenum status(void) { return GL_NO_ERROR; }
#define LOAD_GLES(name) ((void)0)
#define LOAD_GLES2(name) ((void)0)
#define LOAD_GLES_OES(name) ((void)0)
static const char *(*gles_glGetString)(GLenum) = identify;
static void (*gles_glGetProgramiv)(GLuint, GLenum, GLint *) = query;
static void (*gles_glProgramBinary)(GLuint, GLenum, const void *, GLsizei) = load;
static void (*gles_glGetProgramBinary)(GLuint, GLsizei, GLsizei *, GLenum *, void *) = save;
static GLenum (*gles_glGetError)(void) = status;
#include "../gl4es/src/gl/am2arm-cache.h"

int main(void) {
    char folder[] = "/tmp/am2arm-programs-XXXXXX", path[PATH_MAX], other[PATH_MAX];
    shader_t v = {"vertex"}, f = {"fragment"};
    program_t p = {.attach_size = 2, .last_vert = &v, .last_frag = &f};
    unsetenv("AM2ARM_PROGRAM_CACHE");
    assert(!cache_program_path(&p, path));
    assert(mkdtemp(folder) && !setenv("AM2ARM_PROGRAM_CACHE", folder, 1));
    assert(cache_program_path(&p, path));
    assert(!cache_load(1, path));
    cache_save(1, path);
    assert(cache_load(1, path) && attempts == 1);
    reject = 1;
    assert(!cache_load(1, path) && attempts == 2);
    reject = 0;
    version = "driver-two";
    assert(cache_program_path(&p, other) && strcmp(path, other));
    assert(!rename(path, other));
    assert(!cache_load(1, other) && attempts == 2);
    assert(!rename(other, path));
    version = "driver-one";
    f.converted = "other";
    assert(cache_program_path(&p, other) && strcmp(path, other));
    f.converted = "fragment";
    assert(cache_program_path(&p, other) && !strcmp(path, other));
    cache_binding(&p, 2, "position");
    assert(cache_program_path(&p, other) && strcmp(path, other));
    hardext.prgbin_n = 0;
    assert(!cache_program_path(&p, other));
    hardext.prgbin_n = 1;
    device = "other GPU";
    assert(!cache_program_path(&p, other));
    FILE *file = fopen(path, "r+b");
    assert(file && !fseek(file, -1, SEEK_END) && fputc(0, file) == 0 && !fclose(file));
    assert(!cache_load(1, path) && attempts == 2);
    assert(!truncate(path, 1) && !cache_load(1, path));
    assert(!truncate(path, CACHE_MAX + 1024) && !cache_load(1, path));
    cache_save(1, path);
    assert(cache_load(1, path) && attempts == 3);
    assert(!symlink(path, other) && !cache_load(1, other));
    assert(!unlink(other) && !unlink(path));
    available = CACHE_MAX + 1;
    cache_save(1, path);
    assert(access(path, F_OK) && !rmdir(folder));
    puts("Program cache checks passed.");
    return 0;
}
