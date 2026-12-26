/* SPDX-License-Identifier: Apache-2.0 */
/* The reader for JSON, with good, strange and broken texts. The save depends on it. */
#include "../src/game/Json.h"
#include <stdio.h>
#include <string.h>

static int failed;
static void check(bool ok, const char *what) { if (!ok) { printf("WRONG: %s\n", what); failed++; } }

int main(void)
{
    static const char good[] = " { \"a\" : [1, -2.5e1, true, false, null, {}], \"t\" : \"\\u00f1 \\ud83c\\udf3b \\\"q\\\" \\\\ \\n\", \"o\":{\"x\":7} } ";
    json *r = json_read(good, strlen(good));
    const json *a = json_get(r, "a");
    check(r && r->count == 3, "three parts");
    check(a && a->count == 6 && a->first->next->number == -25, "a list with a number like -2.5e1");
    check(!strcmp(json_string(r, "t"), "\xc3\xb1 \xf0\x9f\x8c\xbb \"q\" \\ \n"), "letters, a sunflower and signs");
    const json *o = json_get(r, "o");
    check(o && o->raw_length == 7 && !memcmp(o->raw, "{\"x\":7}", 7), "a part as it was written");
    check(json_number(o, "x", 0) == 7 && json_number(o, "y", 3) == 3 && json_number(NULL, "x", 4) == 4, "a missing part");

    text_buffer t = { 0 };
    text_print(&t, "{\"t\":");
    text_quote(&t, json_string(r, "t"));
    text_print(&t, "}");
    json *again = json_read(t.data, t.length);
    check(again && !strcmp(json_string(again, "t"), json_string(r, "t")), "written and read again");
    json_free(again);
    text_free(&t);
    json_free(r);

    static const char *const broken[] = { "", "{", "[1,", "[1,]", "{\"a\"}", "{\"a\":}", "{a:1}", "\"abc", "\"\\", "\"\\u12", "[1] 2", "tru", "1.2.3", "{\"a\":1", "\xff" };
    for (size_t i = 0; i < sizeof broken / sizeof *broken; i++) {
        r = json_read(broken[i], strlen(broken[i]));
        check(!r, broken[i]);
        json_free(r);
    }
    char deep[1000];
    memset(deep, '[', sizeof deep);
    check(!json_read(deep, sizeof deep), "a thousand lists in each other");
    printf(failed ? "%d wrong\n" : "TestJson: all good\n", failed);
    return failed != 0;
}
