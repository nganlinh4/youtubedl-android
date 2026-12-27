/*
 * Custom QuickJS launcher for Android 15+ (16KB page alignment).
 * Uses dlopen() instead of static NEEDED dependency on libqjs.so so the
 * QuickJS engine and CLI frontend install on demand inside the Python runtime
 * bundle instead of bloating APK jniLibs.
 *
 * Compile with:
 *   aarch64-linux-android24-clang -o libqjs_runner.so qjs_launcher.c \
 *       -ldl -Wl,-z,max-page-size=16384 -Wl,-z,common-page-size=16384 -fPIE -pie -s -O2
 */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*main_fn)(int, char**);

static void* load_private_library(const char* directory, const char* name, int flags) {
    if (!directory || !directory[0]) return dlopen(name, flags);
    size_t size = strlen(directory) + strlen(name) + 2;
    char* path = malloc(size);
    if (!path) return NULL;
    snprintf(path, size, "%s/%s", directory, name);
    void* library = dlopen(path, flags);
    free(path);
    return library;
}

int main(int argc, char* argv[]) {
    const char* library_dir = getenv("SGT_PYTHON_LIBRARY_DIR");
    if (library_dir && library_dir[0]) setenv("LD_LIBRARY_PATH", library_dir, 1);

    void* engine = load_private_library(library_dir, "libqjs.so", RTLD_NOW | RTLD_GLOBAL);
    if (!engine) {
        fprintf(stderr, "qjs_launcher: cannot load libqjs.so: %s\n", dlerror());
        return 127;
    }

    void* cli = load_private_library(library_dir, "libqjs_real.so", RTLD_NOW);
    if (!cli) {
        fprintf(stderr, "qjs_launcher: cannot load libqjs_real.so: %s\n", dlerror());
        return 127;
    }

    main_fn real_main = (main_fn)dlsym(cli, "main");
    if (!real_main) {
        fprintf(stderr, "qjs_launcher: main() not found: %s\n", dlerror());
        return 127;
    }

    return real_main(argc, argv);
}
