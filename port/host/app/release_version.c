/* host/app/release_version.h. */
#include "release_version.h"

#include <ctype.h>
#include <string.h>

/* A version as read: its three numbers (missing ones 0) and its pre-release's text ("beta.193", `pre_length`
 * characters; none: 0), what follows a "+" left out. */
typedef struct Version {
    unsigned long n[3];
    const char *pre;
    size_t pre_length;
} Version;

/* Reads `s` into `v`; 0 when it is no version. A pre-release is parts of letters, digits and "-" between dots. */
static int parse(const char *s, Version *v)
{
    v->n[0] = v->n[1] = v->n[2] = 0;
    v->pre = NULL;
    v->pre_length = 0;
    if (s == NULL) {
        return 0;
    }
    if (*s == 'v' || *s == 'V') {
        ++s;
    }
    for (int i = 0; i < 3; ++i) {
        unsigned long n = 0;
        if (!isdigit((unsigned char)*s)) {
            return 0;
        }
        while (isdigit((unsigned char)*s)) {
            n = n * 10 + (unsigned long)(*s - '0');
            ++s;
        }
        v->n[i] = n;
        if (*s != '.' || i == 2) {
            break;
        }
        ++s;
    }
    if (*s == '-') {
        size_t part = 0;
        v->pre = ++s;
        for (; *s != '\0' && *s != '+'; ++s) {
            if (*s == '.') {
                if (part == 0) {
                    return 0;
                }
                part = 0;
            } else if (isalnum((unsigned char)*s) || *s == '-') {
                ++part;
            } else {
                return 0;
            }
        }
        v->pre_length = (size_t)(s - v->pre);
        if (part == 0) {
            return 0; /* empty, or a part left empty at its end */
        }
    }
    return *s == '\0' || *s == '+';
}

int khdays_version_valid(const char *s)
{
    Version v;
    return parse(s, &v);
}

int khdays_version_prerelease(const char *s)
{
    Version v;
    return parse(s, &v) && v.pre != NULL;
}

/* Whether the `n` characters at `p` are all digits. */
static int digits(const char *p, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        if (!isdigit((unsigned char)p[i])) {
            return 0;
        }
    }
    return 1;
}

/* Two pre-releases part by part: numbers as numbers ("beta.10" after "beta.9"), below any word; words by their
 * characters; with all the same, the one with fewer parts the older. */
static int compare_prerelease(const char *a, size_t na, const char *b, size_t nb)
{
    while (na > 0 && nb > 0) {
        size_t la = 0, lb = 0;
        int order;
        while (la < na && a[la] != '.') {
            ++la;
        }
        while (lb < nb && b[lb] != '.') {
            ++lb;
        }
        if (digits(a, la) && digits(b, lb)) {
            order = la != lb ? (la < lb ? -1 : 1) : memcmp(a, b, la); /* (no leading zeros in a version's parts) */
        } else if (digits(a, la) || digits(b, lb)) {
            order = digits(a, la) ? -1 : 1;
        } else {
            order = memcmp(a, b, la < lb ? la : lb);
            if (order == 0 && la != lb) {
                order = la < lb ? -1 : 1;
            }
        }
        if (order != 0) {
            return order < 0 ? -1 : 1;
        }
        a += la, na -= la, b += lb, nb -= lb;
        if (na > 0) {
            ++a, --na; /* the dot */
        }
        if (nb > 0) {
            ++b, --nb;
        }
    }
    return na == nb ? 0 : (na < nb ? -1 : 1);
}

int khdays_version_compare(const char *a, const char *b)
{
    Version x, y;
    const int va = parse(a, &x), vb = parse(b, &y);
    if (!va || !vb) {
        return va - vb;
    }
    for (int i = 0; i < 3; ++i) {
        if (x.n[i] != y.n[i]) {
            return x.n[i] < y.n[i] ? -1 : 1;
        }
    }
    if (x.pre == NULL || y.pre == NULL) {
        return (x.pre == NULL) - (y.pre == NULL); /* at equal numbers a pre-release is the older */
    }
    return compare_prerelease(x.pre, x.pre_length, y.pre, y.pre_length);
}

static const char *skip_space(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') {
        ++p;
    }
    return p;
}

int khdays_release_tag(const char *json, char *tag, size_t size)
{
    static const char key[] = "\"tag_name\"";
    const char *p = json != NULL ? strstr(json, key) : NULL;
    size_t length = 0;
    if (p == NULL || tag == NULL || size == 0) {
        return 0;
    }
    p = skip_space(p + sizeof(key) - 1);
    if (*p != ':') {
        return 0;
    }
    p = skip_space(p + 1);
    if (*p != '"') {
        return 0;
    }
    ++p;
    /* a version's characters only: the tag goes into the player's text and a web address */
    while (p[length] != '"') {
        const char c = p[length];
        if (!(isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_' || c == '+')) {
            return 0;
        }
        ++length;
    }
    if (length == 0 || length + 1 > size) {
        return 0;
    }
    memcpy(tag, p, length);
    tag[length] = '\0';
    return khdays_version_valid(tag);
}

/* ---- The installer among the release's files ---- */

#define INSTALLER_PREFIX "KH358-2-Days-Port-Setup-"
#define DIGEST_PREFIX "sha256:"

/* Just past the JSON string at `p` (its opening quote); NULL when it never closes. */
static const char *string_end(const char *p)
{
    for (++p; *p != '\0'; ++p) {
        if (*p == '\\') {
            if (p[1] == '\0') {
                return NULL;
            }
            ++p;
        } else if (*p == '"') {
            return p + 1;
        }
    }
    return NULL;
}

/* Just past the JSON value at `p` (an object, an array, a string, a number or a word); NULL when it
 * is cut short or not JSON. `depth` stops a nesting with no end. */
static const char *value_end(const char *p, int depth)
{
    p = skip_space(p);
    if (depth > 64) {
        return NULL;
    }
    if (*p == '"') {
        return string_end(p);
    }
    if (*p == '{' || *p == '[') {
        const char close = *p == '{' ? '}' : ']';
        p = skip_space(p + 1);
        if (*p == close) {
            return p + 1;
        }
        for (;;) {
            if (close == '}') {
                if (*p != '"' || (p = string_end(p)) == NULL || *(p = skip_space(p)) != ':') {
                    return NULL;
                }
                ++p;
            }
            if ((p = value_end(p, depth + 1)) == NULL) {
                return NULL;
            }
            p = skip_space(p);
            if (*p != ',') {
                return *p == close ? p + 1 : NULL;
            }
            p = skip_space(p + 1);
        }
    }
    {
        const char *start = p;
        while (isalnum((unsigned char)*p) || *p == '-' || *p == '+' || *p == '.') {
            ++p;
        }
        return p > start ? p : NULL;
    }
}

/* The JSON string at `p` into `to` (`size` bytes with its NUL), when it has no escapes and fits. */
static int copy_string(const char *p, const char *end, char *to, size_t size)
{
    const size_t n = (size_t)(end - p) - 2;
    if (*p != '"' || n + 1 > size || memchr(p + 1, '\\', n) != NULL) {
        return 0;
    }
    memcpy(to, p + 1, n);
    to[n] = '\0';
    return 1;
}

/* One asset's object (from its '{' to just past its '}'): its fields into `f`; 1 when it is the
 * installer with all of them. */
static int read_asset(const char *p, KhdaysReleaseFile *f)
{
    char digest[80] = "";
    memset(f, 0, sizeof(*f));
    f->size = -1;
    p = skip_space(p + 1);
    while (*p == '"') {
        const char *key = p, *key_end = string_end(p), *value, *end;
        if (key_end == NULL || *(value = skip_space(key_end)) != ':') {
            return 0;
        }
        value = skip_space(value + 1);
        if ((end = value_end(value, 1)) == NULL) {
            return 0;
        }
#define KEY_IS(k) ((size_t)(key_end - key) == sizeof(k) + 1 && memcmp(key + 1, k, sizeof(k) - 1) == 0)
        if (KEY_IS("name")) {
            copy_string(value, end, f->name, sizeof(f->name));
        } else if (KEY_IS("browser_download_url")) {
            copy_string(value, end, f->url, sizeof(f->url));
        } else if (KEY_IS("digest")) {
            copy_string(value, end, digest, sizeof(digest));
        } else if (KEY_IS("size") && isdigit((unsigned char)*value)) {
            f->size = 0;
            for (const char *d = value; d < end && isdigit((unsigned char)*d); ++d) {
                f->size = f->size * 10 + (*d - '0');
            }
        }
#undef KEY_IS
        p = skip_space(end);
        if (*p == ',') {
            p = skip_space(p + 1);
        }
    }
    {
        const size_t name = strlen(f->name), prefix = sizeof(INSTALLER_PREFIX) - 1, hex = 64;
        if (name <= prefix + 4 || strncmp(f->name, INSTALLER_PREFIX, prefix) != 0 ||
            strcmp(f->name + name - 4, ".exe") != 0 || f->url[0] == '\0' || f->size <= 0 ||
            strncmp(digest, DIGEST_PREFIX, sizeof(DIGEST_PREFIX) - 1) != 0 ||
            strlen(digest) != sizeof(DIGEST_PREFIX) - 1 + hex) {
            return 0;
        }
        for (size_t i = 0; i < hex; ++i) {
            const char c = digest[sizeof(DIGEST_PREFIX) - 1 + i];
            if (!isxdigit((unsigned char)c)) {
                return 0;
            }
            f->sha256[i] = (char)tolower((unsigned char)c);
        }
        f->sha256[hex] = '\0';
    }
    return 1;
}

int khdays_release_installer(const char *json, KhdaysReleaseFile *out)
{
    const char *p = json != NULL ? skip_space(json) : NULL;
    if (p == NULL || *p != '{' || out == NULL) {
        return 0;
    }
    /* the top object's members, to its "assets" array */
    p = skip_space(p + 1);
    while (*p == '"') {
        const char *key_end = string_end(p), *value, *end;
        const int assets = key_end != NULL && key_end - p == 8 && memcmp(p, "\"assets\"", 8) == 0;
        if (key_end == NULL || *(value = skip_space(key_end)) != ':') {
            return 0;
        }
        value = skip_space(value + 1);
        if ((end = value_end(value, 0)) == NULL) {
            return 0;
        }
        if (assets && *value == '[') {
            const char *item = skip_space(value + 1);
            while (*item == '{') {
                const char *item_end = value_end(item, 1);
                if (item_end == NULL) {
                    return 0;
                }
                if (read_asset(item, out)) {
                    return 1;
                }
                item = skip_space(item_end);
                if (*item == ',') {
                    item = skip_space(item + 1);
                }
            }
            return 0;
        }
        p = skip_space(end);
        if (*p == ',') {
            p = skip_space(p + 1);
        }
    }
    return 0;
}

/* ---- The newest of several releases ---- */

/* Member `name`'s value in the object at `p` (its '{'), the object's own members only: [*value, *end). 0 when
 * it has none. */
static int member(const char *p, const char *name, const char **value, const char **end)
{
    const size_t length = strlen(name);
    p = skip_space(p + 1);
    while (*p == '"') {
        const char *key_end = string_end(p);
        if (key_end == NULL || *(*value = skip_space(key_end)) != ':') {
            return 0;
        }
        *value = skip_space(*value + 1);
        if ((*end = value_end(*value, 1)) == NULL) {
            return 0;
        }
        if ((size_t)(key_end - p) == length + 2 && memcmp(p + 1, name, length) == 0) {
            return 1;
        }
        p = skip_space(*end);
        if (*p == ',') {
            p = skip_space(p + 1);
        }
    }
    return 0;
}

/* The tag of the release object at `p` into `tag` (TAG_MOST bytes): 1 when it is a version and the release no
 * draft. */
enum { TAG_MOST = 64 };
static int release_tag(const char *p, char *tag)
{
    const char *value, *end;
    if (member(p, "draft", &value, &end) && end - value == 4 && memcmp(value, "true", 4) == 0) {
        return 0;
    }
    if (!member(p, "tag_name", &value, &end) || !copy_string(value, end, tag, TAG_MOST)) {
        return 0;
    }
    for (const char *c = tag; *c != '\0'; ++c) {
        if (!(isalnum((unsigned char)*c) || *c == '.' || *c == '-' || *c == '_' || *c == '+')) {
            return 0; /* (as khdays_release_tag: the tag goes into the player's text and a web address) */
        }
    }
    return khdays_version_valid(tag);
}

int khdays_release_newest(const char *json, const char **start, const char **stop)
{
    const char *p = json != NULL ? skip_space(json) : NULL;
    char tag[TAG_MOST], best_tag[TAG_MOST] = "";
    if (p == NULL || start == NULL || stop == NULL) {
        return 0;
    }
    *start = *stop = NULL;
    if (*p == '{') {
        const char *end = value_end(p, 0);
        if (end == NULL || !release_tag(p, tag)) {
            return 0;
        }
        *start = p, *stop = end;
        return 1;
    }
    if (*p != '[') {
        return 0;
    }
    p = skip_space(p + 1);
    while (*p == '{') {
        const char *end = value_end(p, 1);
        if (end == NULL) {
            break;
        }
        if (release_tag(p, tag) && (*start == NULL || khdays_version_compare(tag, best_tag) > 0)) {
            memcpy(best_tag, tag, sizeof(tag));
            *start = p, *stop = end;
        }
        p = skip_space(end);
        if (*p == ',') {
            p = skip_space(p + 1);
        }
    }
    return *start != NULL;
}
