#define _GNU_SOURCE
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <dlfcn.h>
#include <curl/curl.h>

static bool inside_builder;
typedef size_t (*Builder)(char *, size_t);
static Builder real_builder;
static void *jsonparse_library;

static size_t metadata(char *output, size_t capacity, const char *normal)
{
    const char *mode = getenv("RDKFW_REQUEST_CASE");
    bool oversized = inside_builder && mode && strcmp(mode, "overflow") == 0;
    size_t length = oversized ? 390 : strlen(normal);
    if (capacity <= length) { abort(); }
    if (oversized) {
        memset(output, 'A', length);
        output[length] = '\0';
    } else {
        memcpy(output, normal, length + 1);
    }
    return length;
}

size_t GetPartnerId(char *output, size_t capacity) { return metadata(output, capacity, "lab-partner"); }
size_t GetOsClass(char *output, size_t capacity) { return metadata(output, capacity, "RDK"); }
size_t GetAccountID(char *output, size_t capacity) { return metadata(output, capacity, "lab-account"); }
size_t GetServURL(char *output, size_t capacity)
{
    const char *url = "https://mockxconf:50052/firmwareupdate/getfirmwaredata";
    if (capacity <= strlen(url)) { abort(); }
    strcpy(output, url);
    return strlen(url);
}
bool isDirectCDNEnabled(void)
{
    const char *mode = getenv("RDKFW_REQUEST_DIRECTCDN");
    const bool directcdn = mode && strcmp(mode, "1") == 0;
    fprintf(stderr, "REQUEST_PROBE route=%s\n", directcdn ? "directcdn" : "standard");
    return directcdn;
}

/* The production retry path sleeps for up to 60 seconds after the blocked transport. */
unsigned int sleep(unsigned int seconds)
{
    (void)seconds;
    return 0;
}

int usleep(unsigned int microseconds)
{
    (void)microseconds;
    return 0;
}

int nanosleep(const struct timespec *requested, struct timespec *remaining)
{
    (void)requested;
    if (remaining != NULL) {
        remaining->tv_sec = 0;
        remaining->tv_nsec = 0;
    }
    return 0;
}

/* Call the production builder, recording its result without altering it. */
size_t createJsonString(char *output, size_t capacity)
{
    if (real_builder == NULL) {
        const char *library_path = getenv("RDKFW_JSONPARSE_LIBRARY");
        const char *load_error;
        void *symbol;

        if (library_path == NULL || library_path[0] == '\0') {
            fprintf(stderr, "REQUEST_PROBE error=RDKFW_JSONPARSE_LIBRARY is not set\n");
            abort();
        }
        jsonparse_library = dlopen(library_path, RTLD_NOW | RTLD_LOCAL);
        if (jsonparse_library == NULL) {
            fprintf(stderr, "REQUEST_PROBE error=dlopen(%s): %s\n",
                    library_path, dlerror());
            abort();
        }
        dlerror();
        symbol = dlsym(jsonparse_library, "createJsonString");
        load_error = dlerror();
        if (load_error != NULL || symbol == NULL) {
            fprintf(stderr, "REQUEST_PROBE error=dlsym(createJsonString): %s\n",
                    load_error != NULL ? load_error : "symbol not found");
            abort();
        }
        *(void **)(&real_builder) = symbol;
    }
    inside_builder = true;
    size_t result = real_builder(output, capacity);
    inside_builder = false;
    fprintf(stderr, "REQUEST_PROBE build_failed=%d empty=%d length=%zu\n",
            result == SIZE_MAX, output[0] == '\0', result);
    return result;
}

/* Never send traffic: the control records transport entry, the overflow must not enter it. */
CURLcode curl_easy_perform(CURL *handle)
{
	 char *url = NULL;

    CURLcode info_rc = curl_easy_getinfo(
        handle, CURLINFO_EFFECTIVE_URL, &url);

    if (info_rc == CURLE_OK && url &&
        strstr(url, "/firmwareupdate/getfirmwaredata")) {
        fprintf(stderr, "REQUEST_PROBE xconf_transport url=%s\n", url);
    }

    /* Prevent actual network activity during this test. */
    return CURLE_COULDNT_CONNECT;
}
