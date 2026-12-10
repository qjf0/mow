/* mow alpha 0.0.2 */
#include "mow.h"

#include <stdlib.h>
#include <string.h>

struct runtime rt;

int main(void)
{
	init();
	parse();
	quit();
	return 0;
}

void init(void)
{
	rt.arena.capacity = total_size();
	rt.arena.base     = malloc(rt.arena.capacity);
	rt.arena.used     = 0;
	load_files();
}

void parse(void)
{
	split();

	rt.keys   = malloc(rt.lines_n * sizeof(char *));
	rt.keys_n = 0;

	for (size_t i = 0; i < rt.lines_n; ++i) {
		char *line = rt.lines[i];
		if (line[0] != '@')
			continue;

		char *key = line + 1;
		while (*key == ' ' || *key == '\t')
			++key;
		if (*key == '\0')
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
