/* SPDX-License-Identifier: Apache-2.0 */
/* A small reader for JSON, and a text that grows, to write it. */
#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef enum { JSON_NULL, JSON_FALSE, JSON_TRUE, JSON_NUMBER, JSON_TEXT, JSON_LIST, JSON_OBJECT } json_type;
typedef struct json {
    json_type type;
    double number;
    const char *text;            /* a text, in UTF-8 */
    const char *name;            /* inside an object */
    const char *raw;             /* how it is written in the source, which has to stay as long as this is used */
    size_t raw_length;
    struct json *first, *next;   /* what a list or an object holds, and what follows in the one around it */
    int count;
} json;

/* NULL when it is no JSON. json_free takes what json_read gave, never a part of it. */
json *json_read(const char *source, size_t length);
void json_free(json *root);
/* All of these take NULL, and then give nothing: a missing part needs no test at each step. */
const json *json_get(const json *object, const char *name);
double json_number(const json *object, const char *name, double otherwise);
const char *json_string(const json *object, const char *name);
bool json_true(const json *object, const char *name);

typedef struct { char *data; size_t length, size; bool failed; } text_buffer;
void text_add(text_buffer *t, const char *data, size_t length);
void text_print(text_buffer *t, const char *format, ...) __attribute__((format(printf, 2, 3)));
/* Adds it with its quotes. */
void text_quote(text_buffer *t, const char *text);
void text_free(text_buffer *t);
