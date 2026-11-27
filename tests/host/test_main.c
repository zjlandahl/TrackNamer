/* Host test runner for TrackNamer's pure-C modules. Run: make test */
#include "testlib.h"

void test_discid(void);
void test_charset(void);
void test_cddb(void);
void test_cdremote(void);
void test_prefs(void);

int main(void)
{
    static const struct { const char *name; void (*fn)(void); } suites[] = {
        {"discid", test_discid},
        {"charset", test_charset},
        {"cddb", test_cddb},
        {"cdremote", test_cdremote},
        {"prefs", test_prefs},
    };
    unsigned i;
    for (i = 0; i < sizeof suites / sizeof suites[0]; i++) {
        int before = g_failures;
        printf("%-10s ", suites[i].name);
        fflush(stdout);
        suites[i].fn();
        printf("%s\n", g_failures == before ? "ok" : "FAILED");
    }
    printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
