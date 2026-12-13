#include <assert.h>
#include <stdio.h>
#include "radar_parser.h"

static int near(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

static void test_empty(void) {
    float m = -1.0f;
    assert(radar_cluster(NULL, 0, 0.3f, 3, &m) == 0);
    assert(m == -1.0f);
}

static void test_single(void) {
    float r[] = {1.0f};
    float m = -1.0f;
    assert(radar_cluster(r, 1, 0.3f, 3, &m) == 0);
    assert(m == -1.0f);
    assert(radar_cluster(r, 1, 0.3f, 1, &m) == 1);
    assert(near(m, 1.0f));
}

static void test_book_ceiling_tie(void) {
    float r[] = {2.71f, 2.71f, 2.71f, 2.71f, 2.71f, 0.44f, 0.44f, 0.44f, 0.44f, 0.44f};
    float m = 0;
    assert(radar_cluster(r, 10, 0.3f, 3, &m) == 5);
    assert(near(m, 0.44f));
}

static void test_book_smaller_than_ceiling(void) {
    float r[] = {0.51f, 0.59f, 0.66f, 2.71f, 2.71f, 2.71f, 2.71f, 2.71f};
    float m = 0;
    assert(radar_cluster(r, 8, 0.3f, 3, &m) == 3);
    assert(near(m, 0.59f));
}

static void test_near_ghosts_skipped(void) {
    float r[] = {0.07f, 0.15f, 2.71f, 2.71f, 2.71f};
    float m = 0;
    assert(radar_cluster(r, 5, 0.3f, 3, &m) == 3);
    assert(near(m, 2.71f));
}

static void test_ghosts(void) {
    float r[] = {0.49f, 0.73f, 0.49f, 3.7f, 6.3f};
    float m = 0;
    assert(radar_cluster(r, 5, 0.3f, 3, &m) == 3);
    assert(near(m, 0.57f));
}

int main(void) {
    test_empty(); test_single(); test_book_ceiling_tie();
    test_book_smaller_than_ceiling(); test_near_ghosts_skipped(); test_ghosts();
    puts("cluster ok");
    return 0;
}
