#define _POSIX_C_SOURCE 200809L
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <fcntl.h>
#include <unistd.h>
#include <openssl/evp.h>
#include <limits.h>

char *html_escape(const char *input)
{
    const char *p;
    size_t extra = 0;
    char *output;
    char *q;

    if (input == NULL) input = "";
    for (p = input; *p != '\0'; p++) {
        switch (*p) {
            case '&': extra += 4; break;
            case '<': case '>': extra += 3; break;
            case '"': case '\'': extra += 5; break;
            default: break;
        }
    }
    if (extra > SIZE_MAX - (strlen(input) + 1)) return NULL;
    output = malloc(strlen(input) + extra + 1);
    if (output == NULL) return NULL;
    q = output;
    for (p = input; *p != '\0'; p++) {
        switch (*p) {
            case '&': memcpy(q, "&amp;", 5); q += 5; break;
            case '<': memcpy(q, "&lt;", 4); q += 4; break;
            case '>': memcpy(q, "&gt;", 4); q += 4; break;
            case '"': memcpy(q, "&quot;", 6); q += 6; break;
            case '\'': memcpy(q, "&#39;", 5); q += 5; break;
            default: *q++ = *p; break;
        }
    }
    *q = '\0';
    return output;
}

int url_decode(char *text)
{
    char *src = text;
    char *dst = text;
    if (text == NULL) return -1;
    while (*src != '\0') {
        if (*src == '%' && isxdigit((unsigned char)src[1]) && isxdigit((unsigned char)src[2])) {
            char hex[3] = {src[1], src[2], '\0'};
            char *end = NULL;
            long value = strtol(hex, &end, 16);
            if (end == NULL || *end != '\0') return -1;
            *dst++ = (char)value;
            src += 3;
        } else if (*src == '+') {
            *dst++ = ' ';
            src++;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = '\0';
    return 0;
}

static char *read_post_body(void)
{
    const char *length_text = getenv("CONTENT_LENGTH");
    char *body;
    size_t length;
    char *end;

    if (length_text == NULL || *length_text == '\0') return NULL;
    errno = 0;
    length = strtoul(length_text, &end, 10);
    if (errno != 0 || end == length_text || *end != '\0' || length > RETAIL_BODY_LIMIT) return NULL;
    body = calloc(length + 1, 1);
    if (body == NULL) return NULL;
    if (length > 0 && fread(body, 1, length, stdin) != length) {
        free(body);
        return NULL;
    }
    return body;
}

int cgi_read_request(CgiRequest *request)
{
    const char *method;
    const char *query;

    if (request == NULL) return -1;
    memset(request, 0, sizeof(*request));
    method = getenv("REQUEST_METHOD");
    query = getenv("QUERY_STRING");
    request->method = method == NULL ? NULL : strdup(method);
    request->query = query == NULL ? strdup("") : strdup(query);
    if (request->method == NULL && method != NULL) return -1;
    if (request->query == NULL) return -1;
    request->body = strcmp(request->method != NULL ? request->method : "", "POST") == 0
                    ? read_post_body() : NULL;
    if (request->query[0] != '\0') {
        char *part;
        char *save = NULL;
        for (part = strtok_r(request->query, "&", &save); part != NULL;
             part = strtok_r(NULL, "&", &save)) {
            char *eq = strchr(part, '=');
            if (eq != NULL) *eq = '\0';
            if (url_decode(part) != 0) return -1;
            if (eq != NULL && url_decode(eq + 1) != 0) return -1;
        }
    }
    if (request->body != NULL) {
        char *part;
        char *save = NULL;
        for (part = strtok_r(request->body, "&", &save); part != NULL;
             part = strtok_r(NULL, "&", &save)) {
            char *eq = strchr(part, '=');
            if (eq != NULL) *eq = '\0';
            if (url_decode(part) != 0) return -1;
            if (eq != NULL && url_decode(eq + 1) != 0) return -1;
        }
    }
    return 0;
}

void cgi_free_request(CgiRequest *request)
{
    if (request == NULL) return;
    free(request->method);
    free(request->query);
    free(request->body);
    memset(request, 0, sizeof(*request));
}

const char *cgi_param(const CgiRequest *request, const char *name)
{
    const char *sources[2];
    static char value[RETAIL_BODY_LIMIT];
    size_t i;

    if (request == NULL || name == NULL) return NULL;
    sources[0] = request->query;
    sources[1] = request->body;
    for (i = 0; i < 2; i++) {
        char *copy;
        char *part;
        char *save = NULL;
        if (sources[i] == NULL) continue;
        copy = strdup(sources[i]);
        if (copy == NULL) return NULL;
        for (part = strtok_r(copy, "&", &save); part != NULL;
             part = strtok_r(NULL, "&", &save)) {
            char *eq = strchr(part, '=');
            if (eq != NULL) {
                *eq = '\0';
                if (url_decode(part) == 0 && strcmp(part, name) == 0) {
                    if (url_decode(eq + 1) != 0) {
                        free(copy);
                        return NULL;
                    }
                    if (snprintf(value, sizeof(value), "%s", eq + 1) >= (int)sizeof(value)) {
                        free(copy);
                        return NULL;
                    }
                    free(copy);
                    return value;
                }
            }
        }
        free(copy);
    }
    return NULL;
}

const char *cgi_get_cookie(const char *name)
{
    const char *header;
    static char value[65];

    if (name == NULL) return NULL;
    header = getenv("HTTP_COOKIE");
    if (header == NULL) return NULL;
    if (strstr(header, name) == NULL) return NULL;
    {
        char pattern[128];
        if (snprintf(pattern, sizeof(pattern), "%s=", name) >= (int)sizeof(pattern)) return NULL;
        const char *start = strstr(header, pattern);
        if (start == NULL) return NULL;
        start += strlen(pattern);
        size_t i = 0;
        while (start[i] != '\0' && start[i] != ';' && i + 1 < sizeof(value)) {
            value[i] = start[i];
            i++;
        }
        value[i] = '\0';
    }
    if (value[0] == '\0') return NULL;
    return value;
}

int random_bytes(unsigned char *out, size_t length)
{
    int fd;
    size_t done = 0;
    if (out == NULL) return -1;
    fd = open("/dev/urandom", O_RDONLY);
    if (fd < 0) return -1;
    while (done < length) {
        ssize_t count = read(fd, out + done, length - done);
        if (count < 0) {
            if (errno == EINTR) continue;
            close(fd);
            return -1;
        }
        if (count == 0) {
            close(fd);
            return -1;
        }
        done += (size_t)count;
    }
    if (close(fd) != 0) return -1;
    return 0;
}

int random_hex(char *out, size_t out_len, size_t byte_count)
{
    unsigned char *bytes;
    size_t i;
    static const char hex[] = "0123456789abcdef";

    if (out == NULL || out_len < byte_count * 2 + 1) return -1;
    bytes = malloc(byte_count);
    if (bytes == NULL) return -1;
    if (random_bytes(bytes, byte_count) != 0) {
        free(bytes);
        return -1;
    }
    for (i = 0; i < byte_count; i++) {
        out[i * 2] = hex[(bytes[i] >> 4) & 0xf];
        out[i * 2 + 1] = hex[bytes[i] & 0xf];
    }
    out[byte_count * 2] = '\0';
    free(bytes);
    return 0;
}

int hash_password(const char *password, const char *salt_hex,
                  char *hash_hex, size_t hash_len)
{
    unsigned char salt[16];
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int digest_len = 0;
    EVP_MD_CTX *ctx;
    size_t i;
    static const char hex[] = "0123456789abcdef";

    if (password == NULL || salt_hex == NULL || hash_hex == NULL || hash_len < 65) return -1;
    if (strlen(salt_hex) != 32) return -1;
    for (i = 0; i < 16; i++) {
        char pair[3] = {salt_hex[i * 2], salt_hex[i * 2 + 1], '\0'};
        char *end = NULL;
        long value = strtol(pair, &end, 16);
        if (end == NULL || *end != '\0') return -1;
        salt[i] = (unsigned char)value;
    }
    ctx = EVP_MD_CTX_new();
    if (ctx == NULL) return -1;
    if (EVP_DigestInit_ex(ctx, EVP_sha256(), NULL) != 1 ||
        EVP_DigestUpdate(ctx, salt, sizeof(salt)) != 1 ||
        EVP_DigestUpdate(ctx, password, strlen(password)) != 1 ||
        EVP_DigestFinal_ex(ctx, digest, &digest_len) != 1) {
        EVP_MD_CTX_free(ctx);
        return -1;
    }
    EVP_MD_CTX_free(ctx);
    if (digest_len != 32) return -1;
    for (i = 0; i < digest_len; i++) {
        hash_hex[i * 2] = hex[(digest[i] >> 4) & 0xf];
        hash_hex[i * 2 + 1] = hex[digest[i] & 0xf];
    }
    hash_hex[64] = '\0';
    return 0;
}

void http_header(const char *status, const char *content_type,
                 const char *extra)
{
    printf("Status: %s\r\n", status);
    printf("Content-Type: %s\r\n", content_type);
    if (extra != NULL) printf("%s\r\n", extra);
    printf("Cache-Control: no-store\r\n\r\n");
}
