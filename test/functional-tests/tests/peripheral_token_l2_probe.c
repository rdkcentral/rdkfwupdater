#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef size_t (*GetJsonValContainingFn)(void *, char *, char *, size_t);

size_t GetJsonValContaining(void *json, char *key, char *output, size_t capacity)
{
    static GetJsonValContainingFn get_json_value;
    const char *replacement;
    const char *marker_path;
    size_t replacement_length;
    size_t parsed_length;
    FILE *marker;
    int marker_fd;

    if (get_json_value == NULL) {
        *(void **)(&get_json_value) = dlsym(RTLD_NEXT, "GetJsonValContaining");
        if (get_json_value == NULL) {
            return 0;
        }
    }

    if (key == NULL || strcmp(key, "remCtrl") != 0) {
        return get_json_value(json, key, output, capacity);
    }

    parsed_length = get_json_value(json, key, output, capacity);

    replacement = getenv("RDKFW013_PERIPHERAL_TOKENS");
    marker_path = getenv("RDKFW013_PROBE_MARKER");
    if (replacement == NULL || parsed_length == 0) {
        return parsed_length;
    }

    replacement_length = strlen(replacement);
    if (output == NULL || capacity == 0) {
        return capacity;
    }
    if (replacement_length >= capacity) {
        memcpy(output, replacement, capacity - 1);
        output[capacity - 1] = '\0';
    } else {
        memcpy(output, replacement, replacement_length + 1);
    }

    marker_fd = marker_path != NULL
        ? open(marker_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600)
        : -1;
    if (marker_fd >= 0 && fchmod(marker_fd, 0600) == 0 &&
        (marker = fdopen(marker_fd, "w")) != NULL) {
        fputs("RDKFW013_PROBE injected\n", marker);
        fclose(marker);
    } else if (marker_fd >= 0) {
        close(marker_fd);
    }
    return replacement_length;
}
