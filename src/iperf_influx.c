/*
 * iperf_influx.c - generic InfluxDB line protocol helpers.
 *
 * See iperf_influx.h for API documentation.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "iperf_influx.h"

int
iperf_influx_sb_reserve(struct iperf_influx_strbuf *sb, size_t extra)
{
    if (sb->len + extra + 1 > sb->cap) {
        size_t newcap = sb->cap ? sb->cap * 2 : 256;
        while (newcap < sb->len + extra + 1)
            newcap *= 2;
        char *nb = (char *) realloc(sb->buf, newcap);
        if (!nb)
            return -1;
        sb->buf = nb;
        sb->cap = newcap;
    }
    return 0;
}

int
iperf_influx_sb_append(struct iperf_influx_strbuf *sb, const char *s)
{
    size_t l = strlen(s);
    if (iperf_influx_sb_reserve(sb, l) < 0)
        return -1;
    memcpy(sb->buf + sb->len, s, l + 1);
    sb->len += l;
    return 0;
}

int
iperf_influx_sb_appendf(struct iperf_influx_strbuf *sb, const char *fmt, ...)
{
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n < 0 || iperf_influx_sb_reserve(sb, (size_t) n) < 0) {
        va_end(ap2);
        return -1;
    }
    vsnprintf(sb->buf + sb->len, sb->cap - sb->len, fmt, ap2);
    va_end(ap2);
    sb->len += (size_t) n;
    return 0;
}

void
iperf_influx_escape_tag(char *dst, size_t dstsize, const char *src)
{
    size_t j = 0;
    for (size_t i = 0; src[i] != '\0' && j + 2 < dstsize; i++) {
        char c = src[i];
        if (c == '\n' || c == '\r') {
            dst[j++] = ' ';
            continue;
        }
        if (c == ',' || c == '=' || c == ' ' || c == '\\')
            dst[j++] = '\\';
        dst[j++] = c;
    }
    dst[j] = '\0';
}

int
iperf_influx_format_scalar(char *dst, size_t dstsize, cJSON *v)
{
    if (cJSON_IsString(v)) {
        snprintf(dst, dstsize, "%s", v->valuestring ? v->valuestring : "");
        return 1;
    } else if (cJSON_IsBool(v)) {
        snprintf(dst, dstsize, "%d", cJSON_IsTrue(v) ? 1 : 0);
        return 1;
    } else if (cJSON_IsNumber(v)) {
        double d = v->valuedouble;
        if (d == (double) (long long) d && d < 9.2e18 && d > -9.2e18) {
            snprintf(dst, dstsize, "%lld", (long long) d);
        } else {
            snprintf(dst, dstsize, "%.6f", d);
            size_t l = strlen(dst);
            if (strchr(dst, '.')) {
                while (l > 1 && dst[l - 1] == '0') {
                    dst[--l] = '\0';
                }
                if (l > 0 && dst[l - 1] == '.') {
                    dst[--l] = '\0';
                }
            }
        }
        return 1;
    }
    return 0;
}

void
iperf_influx_append_tags_from_obj(struct iperf_influx_strbuf *sb,
                                  cJSON *obj,
                                  const char *parent_prefix,
                                  const char *const *skip_keys,
                                  const char *const *unprefixed_objects)
{
    cJSON *child;
    cJSON_ArrayForEach(child, obj) {
        const char *key = child->string;
        if (!key)
            continue;

        if (skip_keys) {
            int skip = 0;
            for (const char *const *k = skip_keys; *k; k++) {
                if (strcmp(key, *k) == 0) { skip = 1; break; }
            }
            if (skip)
                continue;
        }

        if (cJSON_IsObject(child)) {
            int unprefixed = 0;
            if (unprefixed_objects) {
                for (const char *const *k = unprefixed_objects; *k; k++) {
                    if (strcmp(key, *k) == 0) { unprefixed = 1; break; }
                }
            }
            if (unprefixed) {
                iperf_influx_append_tags_from_obj(sb, child, parent_prefix, skip_keys, unprefixed_objects);
            } else {
                char new_prefix[256];
                if (parent_prefix && parent_prefix[0])
                    snprintf(new_prefix, sizeof(new_prefix), "%s_%s", parent_prefix, key);
                else
                    snprintf(new_prefix, sizeof(new_prefix), "%s", key);
                iperf_influx_append_tags_from_obj(sb, child, new_prefix, skip_keys, unprefixed_objects);
            }
        } else if (cJSON_IsArray(child)) {
            /* Arrays are ignored for tag flattening. */
        } else {
            char val[512];
            if (!iperf_influx_format_scalar(val, sizeof(val), child))
                continue;
            char fullkey[256];
            if (parent_prefix && parent_prefix[0])
                snprintf(fullkey, sizeof(fullkey), "%s_%s", parent_prefix, key);
            else
                snprintf(fullkey, sizeof(fullkey), "%s", key);
            char ek[512], ev[1024];
            iperf_influx_escape_tag(ek, sizeof(ek), fullkey);
            iperf_influx_escape_tag(ev, sizeof(ev), val);
            if (ev[0] == '\0')
                continue;
            iperf_influx_sb_appendf(sb, ",%s=%s", ek, ev);
        }
    }
}
