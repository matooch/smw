#ifndef TEST_H
#define TEST_H

#include <stdio.h>

static int g_fail;

#define CHECK(cond) \
	do { if (!(cond)) { \
		printf("%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #cond); \
		++g_fail; \
	} } while (0)

#define TEST_MAIN(body) \
	int main(void) { \
		body; \
		if (g_fail) { printf("%d failed\n", g_fail); return 1; } \
		puts("ok"); \
		return 0; \
	}

#endif