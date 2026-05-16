/*
 * iperf_influx.h - generic InfluxDB line protocol helpers.
 *
 * Provides a small growable string buffer plus utilities to escape
 * tag/field keys and values and to flatten cJSON objects into Influx
 * tag sets.
 *
 * These helpers are independent of the iperf core data structures and
 * could be reused elsewhere.
 */

#ifndef IPERF_INFLUX_H
#define IPERF_INFLUX_H

#include <stddef.h>
#include "cjson.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Growable string buffer.  Zero-initialize to use; free `buf` with free(). */
struct iperf_influx_strbuf {
    char  *buf;
    size_t len;
    size_t cap;
};

/* Ensure `sb` has room for at least `extra` more bytes (plus NUL).
 * Returns 0 on success, -1 on allocation failure. */
int iperf_influx_sb_reserve(struct iperf_influx_strbuf *sb, size_t extra);

/* Append a NUL-terminated string. Returns 0 on success, -1 on failure. */
int iperf_influx_sb_append(struct iperf_influx_strbuf *sb, const char *s);

/* printf-style append. Returns 0 on success, -1 on failure. */
int iperf_influx_sb_appendf(struct iperf_influx_strbuf *sb, const char *fmt, ...)
    __attribute__((format(printf, 2, 3)));

/* Escape a tag/field key or tag value for Influx line protocol.
 * Commas, equals signs, spaces and backslashes are backslash-escaped;
 * newline/carriage-return are replaced with spaces. */
void iperf_influx_escape_tag(char *dst, size_t dstsize, const char *src);

/* Format a scalar cJSON value (string/number/bool) into `dst` without
 * quoting.  Booleans render as 0/1; integral numbers render without a
 * decimal point; floats render with up to 6 fractional digits, trailing
 * zeros stripped.  Returns 1 if a value was written, 0 otherwise. */
int iperf_influx_format_scalar(char *dst, size_t dstsize, cJSON *v);

/* Append ",<key>=<value>" tag entries for each scalar descendant of `obj`.
 *
 *  - Nested objects are recursed into; their keys are joined with the
 *    parent key using "_" UNLESS the parent's key appears in
 *    `unprefixed_objects`, in which case the children are emitted as
 *    direct siblings without a key prefix.
 *  - Keys appearing in `skip_keys` (matched against the raw, unprefixed
 *    child key at any depth) are skipped entirely.
 *  - Arrays are ignored.
 *
 * Both `skip_keys` and `unprefixed_objects` are NULL-terminated arrays
 * of C strings, or NULL.  `parent_prefix` is "" or NULL at the top level. */
void iperf_influx_append_tags_from_obj(struct iperf_influx_strbuf *sb,
                                       cJSON *obj,
                                       const char *parent_prefix,
                                       const char *const *skip_keys,
                                       const char *const *unprefixed_objects);

#ifdef __cplusplus
}
#endif

#endif /* IPERF_INFLUX_H */
