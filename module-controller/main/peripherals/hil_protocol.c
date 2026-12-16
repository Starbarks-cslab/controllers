#include "hil_protocol.h"

#include <stdio.h>
#include <string.h>

static unsigned checksum(const char *data, size_t size)
{
    unsigned char result = 0;
    while (size--) result ^= *data++;
    return result;
}

int hil_encode(char line[HIL_LINE_SIZE], const char *payload)
{
    int n = snprintf(line, HIL_LINE_SIZE, "@H1 %s*%02X\n", payload,
                     checksum(payload, strlen(payload)));
    return n > 0 && n < HIL_LINE_SIZE ? n : 0;
}

static bool number(const char **cursor, uint32_t max, uint32_t *out, char delimiter)
{
    const char *p = *cursor;
    uint64_t n = 0;
    while (*p >= '0' && *p <= '9') {
        n = n * 10 + (*p++ - '0');
        if (n > max) return false;
    }
    if (p == *cursor || *p != delimiter) return false;
    *cursor = p + 1;
    *out = n;
    return true;
}

bool hil_decode(char *line, size_t length, sensor_frame_t *frame)
{
    if (length < 15 || length >= HIL_LINE_SIZE || memcmp(line, "@H1 SENSOR ", 11) ||
        line[length - 1] != '\n' || line[length - 4] != '*' ||
        memchr(line, 0, length)) return false;
    const char hex[] = "0123456789ABCDEF";
    unsigned sum = checksum(line + 4, length - 8);
    if (line[length - 3] != hex[sum >> 4] || line[length - 2] != hex[sum & 15]) return false;
    line[length - 4] = 0;
    const char *p = line + 11;
    uint32_t weight, blocked, reached;
    sensor_frame_t f;
    if (!number(&p, UINT32_MAX, &f.seq, ' ')) return false;
    bool negative = *p == '-';
    if (negative) ++p;
    if (!number(&p, INT32_MAX, &weight, ' ') ||
        !number(&p, 1, &blocked, ' ') ||
        !number(&p, UINT32_MAX, &f.entries, ' ') ||
        !number(&p, UINT32_MAX, &f.servo_id, ' ') ||
        !number(&p, 1, &reached, 0)) return false;
    f.mg = negative ? -(int32_t)weight : (int32_t)weight;
    f.blocked = blocked;
    f.reached = reached;
    *frame = f;
    return true;
}
