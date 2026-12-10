#include "../mow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char *const color_mark  = "\033[1;33m";
static const char *const color_key   = "\033[1;36m";
static const char *const color_body  = "\033[0;37m";
static const char *const color_dim   = "\033[2m";
static const char *const color_reset = "\033[0m";

static int use_color = 1;

static const char *c(const char *code)
{
	return use_color ? code : "";
}

static void print_key(const char *key, size_t nlines, int with_count)
{
	printf("%s@%s %s%s%s",
	       c(color_mark), c(color_reset),
	       c(color_key), key, c(color_reset));

	if (with_count)
		printf(" %s[%zu lines]%s",
		       c(color_dim), nlines, c(color_reset));

	putchar('\n');
}

static size_t body_len(const struct entity *e)
{
	size_t n = e->nlines;
	while (n > 0 && rt.lines[e->start + n - 1][0] == '\0')
		--n;
	return n;
}

static void list_keys(void)
{
	for (size_t i = 0; i < rt.keys_n; ++i)
		print_key(rt.keys[i], 0, 0);
}

static void list_all(void)
{
	for (size_t i = 0; i < rt.keys_n; ++i) {
		struct entity *e = search(rt.keys[i]);
		if (!e)
			continue;

		if (i > 0)
			putchar('\n');

		size_t n = body_len(e);
		print_key(e->key, n, 1);

		for (size_t j = 0; j < n; ++j)
			printf("  %s%s%s\n",
			       c(color_body),
			       rt.lines[e->start + j],
			       c(color_reset));
	}
}

int mode_test_list(int argc, char **argv)
{
	const char *color = getenv("MOW_COLOR");

	if (color && strcmp(color, "always") == 0)
		use_color = 1;
	else if (color && strcmp(color, "never") == 0)
		use_color = 0;
	else
		use_color = isatty(STDOUT_FILENO) && getenv("NO_COLOR") == NULL;

	if (argc < 2 || strcmp(argv[1], "keys") == 0) {
		list_keys();
		return 0;
	}

	if (strcmp(argv[1], "all") == 0) {
		list_all();
		return 0;
	}

	fprintf(stderr, "usage: mow test-list [keys|all]\n");
	return 1;
}
