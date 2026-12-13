/**
 * @file test.h
 * @brief Minimal unit-test helpers (no external framework needed).
 *
 * Usage, in tests/test_<module>.c:
 *
 *     #include "test.h"
 *
 *     static void test_something(void)
 *     {
 *         CHECK(1 + 1 == 2);
 *         CHECK_EQ_INT(gray_get(img, 0, 0), 42);
 *         CHECK_NEAR(value, 3.14, 1e-9);
 *     }
 *
 *     int main(void)
 *     {
 *         RUN_TEST(test_something);
 *         return TEST_REPORT();
 *     }
 *
 * `make test` builds and runs every tests/test_*.c file.
 */
#ifndef TEST_H
#define TEST_H

#include <math.h>
#include <stdio.h>

static int test_failures = 0;
static int test_count = 0;

#define CHECK(cond)                                                             \
    do {                                                                        \
        if (!(cond)) {                                                          \
            fprintf(stderr, "  %s:%d: CHECK failed: %s\n", __FILE__, __LINE__,  \
                    #cond);                                                     \
            test_failures++;                                                    \
        }                                                                       \
    } while (0)

#define CHECK_EQ_INT(actual, expected)                                          \
    do {                                                                        \
        long long a_ = (long long)(actual), e_ = (long long)(expected);         \
        if (a_ != e_) {                                                         \
            fprintf(stderr, "  %s:%d: %s == %lld, expected %lld\n", __FILE__,   \
                    __LINE__, #actual, a_, e_);                                 \
            test_failures++;                                                    \
        }                                                                       \
    } while (0)

#define CHECK_NEAR(actual, expected, tol)                                       \
    do {                                                                        \
        double a_ = (actual), e_ = (expected);                                  \
        if (!(fabs(a_ - e_) <= (tol))) {                                        \
            fprintf(stderr, "  %s:%d: %s == %g, expected %g\n", __FILE__,       \
                    __LINE__, #actual, a_, e_);                                 \
            test_failures++;                                                    \
        }                                                                       \
    } while (0)

#define RUN_TEST(fn)                                                            \
    do {                                                                        \
        int before_ = test_failures;                                            \
        fn();                                                                   \
        test_count++;                                                           \
        printf("%s %s\n", test_failures == before_ ? "[ OK ]" : "[FAIL]", #fn); \
    } while (0)

/* Prints a summary; returns the exit code for main (0 = all passed). */
#define TEST_REPORT()                                                           \
    (printf("%d test(s), %d failed check(s)\n", test_count, test_failures),     \
     test_failures != 0)

#endif /* TEST_H */
