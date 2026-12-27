#include "core/browser_page.h"
#include "core/project_browser.h"
#include "test_util.h"

void test_browser_page(void) {
    char path[32];
    CHECK_STR_EQ(project_source_name("MAIN.BAS", "main.bas", 32), "MAIN.BAS");
    CHECK_STR_EQ(project_source_name("LONG~1.FOR", "hello forth.forth", 32), "hello forth.forth");
    CHECK_STR_EQ(project_source_name("LONG~1.PIL", "a long file.pilot", 32), "LONG~1.PIL");
    CHECK_STR_EQ(project_source_name("MAIN.TC", NULL, 32), "MAIN.TC");
    CHECK(project_source_name("MAIN.BAS", "main.bas-not-source", 32) == NULL);
    CHECK(project_source_name("MAIN.FOR", "very very very very long file.forth", 32) == NULL);
    CHECK(project_source_name("MAIN.TXT", NULL, 32) == NULL);
    CHECK(project_source_name("MAIN.C", "../main.c", 32) == NULL);
    CHECK(project_join("/", "a.bas", path, sizeof path));
    CHECK_STR_EQ(path, "/a.bas");
    CHECK(project_join("/work", "a.fth", path, sizeof path));
    CHECK_STR_EQ(path, "/work/a.fth");
    CHECK(project_join("/work/", "A.C", path, sizeof path));
    CHECK_STR_EQ(path, "/work/A.C");
    CHECK(!project_join("/work", "../a.bas", path, sizeof path));
    CHECK(!project_join("/work", "/a.bas", path, sizeof path));
    CHECK(!project_join("/work", "a.c ", path, sizeof path));
    CHECK(!project_join("/work", "a\\b.c", path, sizeof path));
    CHECK(!project_join("/work", "a.c", path, 9));
    CHECK(project_join("/work", "a.c", path, 10));
    CHECK(!project_join("relative", "a.c", path, sizeof path));
    CHECK(!project_leaf_valid(NULL));
    /* Pagination counts matching entries, not unrelated files. */
    browser_page_t projects = {0};
    for (unsigned i = 0; i < 200; ++i)
        if (project_source_name(i % 3 ? "NOTE.TXT" : "MAIN.BAS", NULL, 32))
            (void)browser_accept(&projects, 64);
    CHECK_EQ(projects.seen, 67);
    CHECK(browser_step(&projects, 64, 1));
    CHECK_EQ(projects.offset, 64);
    CHECK_EQ(browser_index(0, 0, 0), -1);
    CHECK_EQ(browser_index(0, 1, 3), -1);
    CHECK_EQ(browser_index(1, 1, 3), 0);
    CHECK_EQ(browser_index(3, 1, 3), 2);
    CHECK_EQ(browser_index(4, 1, 3), -1);
    const unsigned sizes[] = {0, 1, 63, 64, 65, 128, 129, 513};
    for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        browser_page_t page = {0};
        unsigned expected = 0;
        do {
            page.seen = 0;
            unsigned retained = 0;
            for (unsigned j = 0; j < sizes[i]; ++j) {
                if (browser_accept(&page, 64)) {
                    CHECK_EQ(j, expected);
                    expected++;
                    retained++;
                }
            }
            CHECK(retained <= 64);
        } while (browser_step(&page, 64, 1));
        CHECK_EQ(expected, sizes[i]);
        while (browser_step(&page, 64, -1))
            CHECK(page.offset < sizes[i]);
        CHECK_EQ(page.offset, 0);
    }
}
