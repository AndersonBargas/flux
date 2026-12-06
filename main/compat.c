/* Minimal C runtime for a SolarOS native module.
 *
 * The ELF loader exposes only the versioned host symbol, so the module cannot
 * import libc or libgcc helpers. This file supplies the small set of routines
 * the renderer and the app use. Keep it free of recursive library calls. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FLUX_EXPORT __attribute__((used, visibility("default")))

FLUX_EXPORT void *memcpy(void *dest, const void *src, size_t count)
{
    unsigned char *out = dest;
    const unsigned char *in = src;
    for (size_t i = 0U; i < count; i++) {
        out[i] = in[i];
    }
    return dest;
}

FLUX_EXPORT void *memmove(void *dest, const void *src, size_t count)
{
    unsigned char *out = dest;
    const unsigned char *in = src;
    if (out < in) {
        for (size_t i = 0U; i < count; i++) {
            out[i] = in[i];
        }
    } else if (out > in) {
        for (size_t i = count; i > 0U; i--) {
            out[i - 1U] = in[i - 1U];
        }
    }
    return dest;
}

FLUX_EXPORT void *memset(void *dest, int value, size_t count)
{
    unsigned char *out = dest;
    for (size_t i = 0U; i < count; i++) {
        out[i] = (unsigned char)value;
    }
    return dest;
}

FLUX_EXPORT int memcmp(const void *left, const void *right, size_t count)
{
    const unsigned char *a = left;
    const unsigned char *b = right;
    for (size_t i = 0U; i < count; i++) {
        if (a[i] != b[i]) {
            return a[i] < b[i] ? -1 : 1;
        }
    }
    return 0;
}

FLUX_EXPORT size_t strlen(const char *text)
{
    size_t length = 0U;
    while (text != NULL && text[length] != '\0') {
        length++;
    }
    return length;
}

FLUX_EXPORT int strcmp(const char *left, const char *right)
{
    while (left != NULL && right != NULL && *left != '\0' && *left == *right) {
        left++;
        right++;
    }
    if (left == NULL || right == NULL) {
        return left == right ? 0 : (left == NULL ? -1 : 1);
    }
    return (unsigned char)*left < (unsigned char)*right ? -1 :
        ((unsigned char)*left > (unsigned char)*right ? 1 : 0);
}

FLUX_EXPORT int strncmp(const char *left, const char *right, size_t count)
{
    for (size_t i = 0U; i < count; i++) {
        const unsigned char a = left != NULL ? (unsigned char)left[i] : 0U;
        const unsigned char b = right != NULL ? (unsigned char)right[i] : 0U;
        if (a != b) {
            return a < b ? -1 : 1;
        }
        if (a == 0U) {
            return 0;
        }
    }
    return 0;
}

FLUX_EXPORT char *strcpy(char *dest, const char *src)
{
    size_t i = 0U;
    while (src != NULL && src[i] != '\0') {
        dest[i] = src[i];
        i++;
    }
    dest[i] = '\0';
    return dest;
}

FLUX_EXPORT char *strncpy(char *dest, const char *src, size_t count)
{
    size_t i = 0U;
    while (src != NULL && src[i] != '\0' && i < count) {
        dest[i] = src[i];
        i++;
    }
    while (i < count) {
        dest[i++] = '\0';
    }
    return dest;
}

FLUX_EXPORT char *strchr(const char *text, int value)
{
    if (text == NULL) {
        return NULL;
    }
    for (;;) {
        if (*text == (char)value) {
            return (char *)text;
        }
        if (*text == '\0') {
            return NULL;
        }
        text++;
    }
}

/* 64-bit helpers are normally supplied by libgcc. Defining them here keeps the
 * module free of imports even on a toolchain that omits libgcc from the link. */
static uint64_t udivmod64(uint64_t numerator, uint64_t denominator, uint64_t *remainder)
{
    if (denominator == 0U) {
        if (remainder != NULL) {
            *remainder = 0U;
        }
        return 0U;
    }
    uint64_t quotient = 0U;
    uint64_t rest = 0U;
    uint64_t bit = 0x8000000000000000ULL;
    for (int i = 0; i < 64; i++) {
        rest = (rest << 1U) | ((numerator & bit) != 0U ? 1U : 0U);
        if (rest >= denominator) {
            rest -= denominator;
            quotient |= bit;
        }
        bit >>= 1U;
    }
    if (remainder != NULL) {
        *remainder = rest;
    }
    return quotient;
}

FLUX_EXPORT uint64_t __udivdi3(uint64_t numerator, uint64_t denominator)
{
    return udivmod64(numerator, denominator, NULL);
}

FLUX_EXPORT uint64_t __umoddi3(uint64_t numerator, uint64_t denominator)
{
    uint64_t remainder = 0U;
    (void)udivmod64(numerator, denominator, &remainder);
    return remainder;
}

FLUX_EXPORT int64_t __divdi3(int64_t numerator, int64_t denominator)
{
    const bool negative = (numerator < 0) != (denominator < 0);
    const uint64_t a = numerator < 0 ? (uint64_t)(-(numerator + 1)) + 1U :
        (uint64_t)numerator;
    const uint64_t b = denominator < 0 ? (uint64_t)(-(denominator + 1)) + 1U :
        (uint64_t)denominator;
    const uint64_t result = udivmod64(a, b, NULL);
    return negative ? -(int64_t)result : (int64_t)result;
}

FLUX_EXPORT int64_t __moddi3(int64_t numerator, int64_t denominator)
{
    const uint64_t a = numerator < 0 ? (uint64_t)(-(numerator + 1)) + 1U :
        (uint64_t)numerator;
    const uint64_t b = denominator < 0 ? (uint64_t)(-(denominator + 1)) + 1U :
        (uint64_t)denominator;
    uint64_t remainder = 0U;
    (void)udivmod64(a, b, &remainder);
    return numerator < 0 ? -(int64_t)remainder : (int64_t)remainder;
}

FLUX_EXPORT uint64_t __muldi3(uint64_t left, uint64_t right)
{
    const uint32_t left_low = (uint32_t)left;
    const uint32_t left_high = (uint32_t)(left >> 32U);
    const uint32_t right_low = (uint32_t)right;
    const uint32_t right_high = (uint32_t)(right >> 32U);
    const uint64_t low = (uint64_t)left_low * right_low;
    const uint64_t middle = (uint64_t)left_low * right_high +
        (uint64_t)left_high * right_low;
    return low + (middle << 32U);
}
