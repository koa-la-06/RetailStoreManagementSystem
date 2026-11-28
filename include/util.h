#ifndef RETAIL_UTIL_H
#define RETAIL_UTIL_H

#include <stddef.h>

typedef struct {
    char *method;
    char *query;
    char *body;
} CgiRequest;

#define RETAIL_BODY_LIMIT (64U * 1024U)

char *html_escape(const char *input);
int url_decode(char *text);
int cgi_read_request(CgiRequest *request);
void cgi_free_request(CgiRequest *request);
const char *cgi_param(const CgiRequest *request, const char *name);
const char *cgi_get_cookie(const char *name);
int random_bytes(unsigned char *out, size_t length);
int random_hex(char *out, size_t out_len, size_t byte_count);
int hash_password(const char *password, const char *salt_hex,
                  char *hash_hex, size_t hash_len);
void http_header(const char *status, const char *content_type,
                 const char *extra);

#endif
