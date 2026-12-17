/* AM2ARM native Wayland. Never require an on-card program to start the game. */
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>

/* The Linux runner already loads libcrypto. Standalone GL clients may not. */
extern unsigned char *SHA256(const unsigned char *, size_t, unsigned char *)
    __attribute__((weak, visibility("default")));

enum { CACHE_MAX = 256 * 1024, KEY_SIZE = 32 };
typedef unsigned char cache_key_t[KEY_SIZE];

/* Include every pre-link binding, even if GL later aliases the same index.
 * clear_program() discards the transient attribute table before linking. */
static void cache_binding(program_t *program, GLuint index, const char *name) {
    if (!SHA256 || !getenv("AM2ARM_PROGRAM_CACHE")) return;
    struct { cache_key_t previous, name; GLuint index; } key = {0};
    memcpy(key.previous, program->bindings_key, KEY_SIZE);
    key.index = index;
    if (!SHA256((const unsigned char *)name, strlen(name), key.name) ||
        !SHA256((const unsigned char *)&key, sizeof key, program->bindings_key))
        program->skip_cache = 1;
}

static int cache_program_path(program_t *program, char *path) {
    const char *dir = getenv("AM2ARM_PROGRAM_CACHE");
    if (!dir || *dir != '/' || !SHA256 || !hardext.prgbinary || hardext.prgbin_n <= 0 ||
        program->skip_cache || program->linked || program->attach_size != 2 ||
        !program->last_vert || !program->last_frag)
        return 0;
    LOAD_GLES(glGetString);
    if (!gles_glGetString) return 0;
    const char *renderer = (const char *)gles_glGetString(GL_RENDERER);
    const char *vendor = (const char *)gles_glGetString(GL_VENDOR);
    const char *version = (const char *)gles_glGetString(GL_VERSION);
    if (!vendor || strcmp(vendor, "ARM") || !renderer || strncmp(renderer, "Mali-G", 6) ||
        !version || !*version) return 0;
    const char *inputs[] = { vendor, renderer, version, program->last_vert->converted,
                             program->last_frag->converted };
    cache_key_t keys[6], digest;
    for (size_t i = 0; i < 5; i++) {
        if (!inputs[i] || !SHA256((const unsigned char *)inputs[i], strlen(inputs[i]), keys[i]))
            return 0;
    }
    memcpy(keys[5], program->bindings_key, KEY_SIZE);
    if (!SHA256((const unsigned char *)keys, sizeof keys, digest)) return 0;
    char name[2 * KEY_SIZE + 1];
    for (int i = 0; i < KEY_SIZE; i++) snprintf(name + i * 2, 3, "%02x", digest[i]);
    int n = snprintf(path, PATH_MAX, "%s/v1-%s.bin", dir, name);
    return n > 0 && n < PATH_MAX - 12;
}

/* Hash the key, format and binary together. A copied or torn file is a miss. */
typedef struct {
    cache_key_t digest, key;
    GLenum format;
    unsigned char bytes[];
} cached_program_t;

static int cache_checksum(cached_program_t *record, size_t total, const char *path, int writing) {
    cache_key_t key, digest;
    const char *name = strrchr(path, '/') + 1;
    if (!SHA256((const unsigned char *)name, strlen(name), key)) return 0;
    if (writing) memcpy(record->key, key, KEY_SIZE);
    else if (memcmp(record->key, key, KEY_SIZE)) return 0;
    if (!SHA256((const unsigned char *)record + KEY_SIZE, total - KEY_SIZE, digest)) return 0;
    if (writing) memcpy(record->digest, digest, KEY_SIZE);
    return !memcmp(record->digest, digest, KEY_SIZE);
}

static int cache_load(GLuint id, const char *path) {
    LOAD_GLES_OES(glProgramBinary);
    LOAD_GLES2(glGetProgramiv);
    LOAD_GLES(glGetError);
    if (!gles_glProgramBinary || !gles_glGetProgramiv || !gles_glGetError) return 0;
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return 0;
    struct stat st;
    GLint linked = GL_FALSE;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size > (off_t)sizeof(cached_program_t)
        && st.st_size <= (off_t)(sizeof(cached_program_t) + CACHE_MAX)) {
        cached_program_t *record = malloc(st.st_size);
        if (record && read(fd, record, st.st_size) == st.st_size &&
            cache_checksum(record, st.st_size, path, 0)) {
            gles_glProgramBinary(id, record->format, record->bytes, st.st_size - sizeof *record);
            gles_glGetProgramiv(id, GL_LINK_STATUS, &linked);
            if (gles_glGetError() != GL_NO_ERROR) linked = GL_FALSE;
        }
        free(record);
    }
    close(fd);
    return linked == GL_TRUE;
}

static void cache_save(GLuint id, const char *path) {
    LOAD_GLES_OES(glGetProgramBinary);
    LOAD_GLES2(glGetProgramiv);
    LOAD_GLES(glGetError);
    if (!gles_glGetProgramBinary || !gles_glGetProgramiv || !gles_glGetError) return;
    GLint limit = 0;
    gles_glGetProgramiv(id, GL_PROGRAM_BINARY_LENGTH_OES, &limit);
    if (gles_glGetError() != GL_NO_ERROR || limit <= 0 || limit > CACHE_MAX) return;
    cached_program_t *record = malloc(sizeof *record + limit);
    if (!record) return;
    GLsizei size = 0;
    gles_glGetProgramBinary(id, limit, &size, &record->format, record->bytes);
    if (gles_glGetError() == GL_NO_ERROR && size > 0 && size <= limit) {
        size_t total = sizeof *record + size;
        char temp[PATH_MAX];
        int n = snprintf(temp, sizeof temp, "%s.XXXXXX", path);
        if (n > 0 && n < PATH_MAX && cache_checksum(record, total, path, 1)) {
            int fd = mkstemp(temp);
            if (fd >= 0) {
                ssize_t written = write(fd, record, total);
                if (close(fd) || written != (ssize_t)total || rename(temp, path)) unlink(temp);
            }
        }
    }
    free(record);
}
