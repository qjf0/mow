#ifndef MOW_H
#define MOW_H

#include <stddef.h>
#include "config.h"

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

struct mode {
	const char *name;
	const char *description;
	int (*run)(int argc, char **argv);
};

extern const struct mode modes[];
extern const size_t modes_n;

struct entity {
	char *key;
	size_t start;
	size_t nlines;

	struct entity *next;
};

struct runtime {
	struct {
		unsigned char *base;
		size_t capacity;
		size_t used;
	} arena;

	struct {
		size_t offset;
		size_t size;
	} files[ARRAY_LEN(paths)];

	struct {
		struct entity **buckets;
		size_t capacity;
		size_t used;
	} hash_map;

	char **lines;
	size_t lines_n;

	char **keys;
	size_t keys_n;
};

extern struct runtime rt;

size_t total_size(void);
void load_files(void);
size_t hm_hash(const char *s);
void hm_add(char *key, size_t start);
struct entity *search(char *key);
void split(void);
void sort_keys(void);
char **extract(const char *pattern, size_t *n);

void init(void);
void parse(void);
void quit(void);

#endif
