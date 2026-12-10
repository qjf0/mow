/* mow alpha 0.0.5 */

#include "mow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct runtime rt;

#define MOW_DECL(id, cli, desc) int mode_##id(int argc, char **argv);
MOW_MODES(MOW_DECL)
#undef MOW_DECL

#define MOW_ENTRY(id, cli, desc) { cli, desc, mode_##id },
const struct mode modes[] = { MOW_MODES(MOW_ENTRY) };
#undef MOW_ENTRY
const size_t modes_n = ARRAY_LEN(modes);

static void usage(void)
{
	fprintf(stderr, "usage: mow <mode> [args...]\nmodes:\n");
	for (size_t i = 0; i < modes_n; ++i)
		fprintf(stderr, "  %-12s %s\n",
		        modes[i].name, modes[i].description);
}

static int dispatch(int argc, char **argv)
{
	for (size_t i = 0; i < modes_n; ++i)
		if (strcmp(argv[0], modes[i].name) == 0)
			return modes[i].run(argc, argv);

	fprintf(stderr, "mow: unknown mode: %s\n", argv[0]);
	return 1;
}

int main(int argc, char **argv)
{
	init();
	parse();

	int status;
	if (argc > 1) {
		status = dispatch(argc - 1, argv + 1);
	} else {
		usage();
		status = 1;
	}

	quit();
	return status;
}

void init(void)
{
	rt.arena.capacity = total_size();
	rt.arena.base     = malloc(rt.arena.capacity);
	rt.arena.used     = 0;
	load_files();
}

static char *key_of(char *line)
{
	if (line[0] != '@')
		return NULL;

	char *key = line + 1;
	while (*key == ' ' || *key == '\t')
		++key;

	return *key == '\0' ? NULL : key;
}

void parse(void)
{
	split();

	rt.keys_n = 0;
	for (size_t i = 0; i < rt.lines_n; ++i)
		if (key_of(rt.lines[i]))
			++rt.keys_n;

	rt.keys = malloc(rt.keys_n * sizeof(char *));
	rt.keys_n = 0;

	for (size_t i = 0; i < rt.lines_n; ++i) {
		char *key = key_of(rt.lines[i]);
		if (!key)
			continue;

		size_t start = i + 1;
		size_t end   = start;
		while (end < rt.lines_n && rt.lines[end][0] != '@')
			++end;

		hm_add(key, start);
		struct entity *e = search(key);
		if (e)
			e->nlines = end - start;

		i = end - 1;
	}

	sort_keys();
}

void quit(void)
{
	free(rt.lines);
	rt.lines   = NULL;
	rt.lines_n = 0;

	free(rt.keys);
	rt.keys   = NULL;
	rt.keys_n = 0;

	for (size_t i = 0; i < rt.hash_map.capacity; ++i) {
		struct entity *e = rt.hash_map.buckets[i];
		while (e) {
			struct entity *nx = e->next;
			free(e);
			e = nx;
		}
	}

	free(rt.hash_map.buckets);
	rt.hash_map.buckets  = NULL;
	rt.hash_map.capacity = rt.hash_map.used = 0;

	free(rt.arena.base);
	rt.arena.base     = NULL;
	rt.arena.capacity = rt.arena.used = 0;
}
