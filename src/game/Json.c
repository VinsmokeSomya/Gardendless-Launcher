/* SPDX-License-Identifier: Apache-2.0 */
#include "Json.h"
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* All parts of one source lie in blocks that belong to its root, so they are freed together. */
typedef struct block { struct block *next; size_t used, size; _Alignas(16) char data[]; } block;
typedef struct { const char *at, *end; block *blocks; int depth; } reader;
typedef struct { json root; block *blocks; } document;

static void *take(reader *r, size_t n)
{
    n = (n + 15) & ~(size_t)15;
    if (!r->blocks || r->blocks->size - r->blocks->used < n) {
        size_t size = n > 1 << 16 ? n : 1 << 16;
        block *b = malloc(sizeof *b + size);
        if (!b) return NULL;
        *b = (block){ .next = r->blocks, .size = size };
        r->blocks = b;
    }
    void *p = r->blocks->data + r->blocks->used;
    r->blocks->used += n;
    return memset(p, 0, n);
}

static void skip(reader *r) { while (r->at < r->end && (*r->at == ' ' || *r->at == '\n' || *r->at == '\r' || *r->at == '\t')) r->at++; }
static bool word(reader *r, const char *w)
{
    size_t n = strlen(w);
    if ((size_t)(r->end - r->at) < n || memcmp(r->at, w, n)) return false;
    r->at += n;
    return true;
}

static int hex4(const char *p)
{
    int v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (d < 0) return -1;
        v = v * 16 + d;
    }
    return v;
}

static const char *read_text(reader *r)
{
    if (r->at >= r->end || *r->at != '"') return NULL;
    const char *p = ++r->at;
    while (p < r->end && *p != '"') p += *p == '\\' && p + 1 < r->end ? 2 : 1;
    if (p >= r->end) return NULL;
    char *text = take(r, (size_t)(p - r->at) + 1), *out = text;   /* never longer than its source */
    if (!text) return NULL;
    while (r->at < p) {
        char c = *r->at++;
        if (c != '\\') { *out++ = c; continue; }
        c = *r->at++;
        if (c != 'u') { *out++ = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c; continue; }
        int v = p - r->at >= 4 ? hex4(r->at) : -1;
        if (v < 0) return NULL;
        r->at += 4;
        if (v >= 0xd800 && v < 0xdc00 && p - r->at >= 6 && r->at[0] == '\\' && r->at[1] == 'u') {
            int low = hex4(r->at + 2);
            if (low >= 0xdc00 && low < 0xe000) { v = 0x10000 + ((v - 0xd800) << 10) + (low - 0xdc00); r->at += 6; }
        }
        if (v < 0x80) *out++ = (char)v;
        else if (v < 0x800) { *out++ = (char)(0xc0 | v >> 6); *out++ = (char)(0x80 | (v & 63)); }
        else if (v < 0x10000) { *out++ = (char)(0xe0 | v >> 12); *out++ = (char)(0x80 | (v >> 6 & 63)); *out++ = (char)(0x80 | (v & 63)); }
        else { *out++ = (char)(0xf0 | v >> 18); *out++ = (char)(0x80 | (v >> 12 & 63)); *out++ = (char)(0x80 | (v >> 6 & 63)); *out++ = (char)(0x80 | (v & 63)); }
    }
    *out = 0;
    r->at = p + 1;
    return text;
}

static bool read_value(reader *r, json *v);

static bool read_inside(reader *r, json *v, char close)
{
    json **last = &v->first;
    r->at++;
    if (++r->depth > 200) return false;
    skip(r);
    if (r->at < r->end && *r->at == close) { r->at++; r->depth--; return true; }
    for (;;) {
        json *part = take(r, sizeof *part);
        if (!part) return false;
        if (close == '}') {
            skip(r);
            if (!(part->name = read_text(r))) return false;
            skip(r);
            if (!word(r, ":")) return false;
        }
        if (!read_value(r, part)) return false;
        *last = part;
        last = &part->next;
        v->count++;
        skip(r);
        if (word(r, ",")) continue;
        if (r->at >= r->end || *r->at != close) return false;
        r->at++;
        r->depth--;
        return true;
    }
}

static bool read_value(reader *r, json *v)
{
    skip(r);
    if (r->at >= r->end) return false;
    v->raw = r->at;
    bool ok = true;
    char c = *r->at;
    if (c == '{') { v->type = JSON_OBJECT; ok = read_inside(r, v, '}'); }
    else if (c == '[') { v->type = JSON_LIST; ok = read_inside(r, v, ']'); }
    else if (c == '"') { v->type = JSON_TEXT; ok = (v->text = read_text(r)) != NULL; }
    else if (word(r, "true")) v->type = JSON_TRUE;
    else if (word(r, "false")) v->type = JSON_FALSE;
    else if (word(r, "null")) v->type = JSON_NULL;
    else {
        char number[48], *end;
        size_t n = 0;
        while (r->at + n < r->end && n < sizeof number - 1 && strchr("+-.0123456789eE", r->at[n])) { number[n] = r->at[n]; n++; }
        number[n] = 0;
        v->type = JSON_NUMBER;
        v->number = strtod(number, &end);
        ok = n && !*end;
        r->at += n;
    }
    v->raw_length = (size_t)(r->at - v->raw);
    return ok;
}

json *json_read(const char *source, size_t length)
{
    document *d = calloc(1, sizeof *d);
    reader r = { .at = source, .end = source + length };
    if (!d) return NULL;
    bool ok = source && read_value(&r, &d->root);
    skip(&r);
    d->blocks = r.blocks;
    if (ok && r.at == r.end) return &d->root;
    json_free(&d->root);
    return NULL;
}

void json_free(json *root)
{
    document *d = (document *)root;   /* the root is its first member */
    if (!d) return;
    for (block *b = d->blocks, *next; b; b = next) { next = b->next; free(b); }
    free(d);
}

const json *json_get(const json *object, const char *name)
{
    if (!object || object->type != JSON_OBJECT) return NULL;
    for (const json *p = object->first; p; p = p->next) if (!strcmp(p->name, name)) return p;
    return NULL;
}
double json_number(const json *object, const char *name, double otherwise)
{
    const json *p = json_get(object, name);
    return p && p->type == JSON_NUMBER ? p->number : otherwise;
}
const char *json_string(const json *object, const char *name)
{
    const json *p = json_get(object, name);
    return p && p->type == JSON_TEXT ? p->text : "";
}
bool json_true(const json *object, const char *name)
{
    const json *p = json_get(object, name);
    return p && p->type == JSON_TRUE;
}

/* ------------------------------------------------------------------- writing */

void text_add(text_buffer *t, const char *data, size_t length)
{
    if (t->failed) return;
    if (t->length + length + 1 > t->size) {
        size_t size = (t->length + length + 1) * 2;
        char *more = realloc(t->data, size);
        if (!more) { t->failed = true; return; }
        t->data = more;
        t->size = size;
    }
    memcpy(t->data + t->length, data, length);
    t->length += length;
    t->data[t->length] = 0;
}

void text_print(text_buffer *t, const char *format, ...)
{
    char part[512];
    va_list values;
    va_start(values, format);
    int n = vsnprintf(part, sizeof part, format, values);
    va_end(values);
    if (n < 0 || n >= (int)sizeof part) t->failed = true;
    else text_add(t, part, (size_t)n);
}

void text_quote(text_buffer *t, const char *text)
{
    text_add(t, "\"", 1);
    for (const char *from = text;; text++) {
        unsigned char c = (unsigned char)*text;
        if (c >= 0x20 && c != '"' && c != '\\') continue;
        text_add(t, from, (size_t)(text - from));
        if (!c) break;
        if (c < 0x20) text_print(t, "\\u%04x", c);
        else text_print(t, "\\%c", c);
        from = text + 1;
    }
    text_add(t, "\"", 1);
}

void text_free(text_buffer *t)
{
    free(t->data);
    *t = (text_buffer){ 0 };
}
