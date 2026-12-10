#include "mow.h"

#include <sys/stat.h>
#include <sys/types.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

size_t total_size(void)
{
	size_t sum = 0;
	for (size_t i = 0; i < ARRAY_LEN(paths); ++i) {
		struct stat st;
		stat(paths[i], &st);
		sum += (size_t)st.st_size + 1;
	}
	return sum;
}

void load_files(void)
{
	for (size_t i = 0; i < ARRAY_LEN(paths); ++i) {
		int fd = open(paths[i], O_RDONLY);

		struct stat st;
		fstat(fd, &st);

		size_t size = (size_t)st.st_size;

		char *buf = (char *)rt.arena.base + rt.arena.used;
		rt.files[i].offset = rt.arena.used;
		rt.files[i].size   = size;
		rt.arena.used += size + 1;

		size_t got = 0;
		while (got < size)
			got += (size_t)read(fd, buf + got, size - got);

		close(fd);
		buf[got] = '\0';
		rt.files[i].size = got;
	}
}

size_t hm_hash(const char *s)
{
	size_t h = 14695981039346656037ULL;
	while (*s) {
		h ^= (unsigned char)*s++;
		h *= 1099511628211ULL;
	}
	return h;
}

struct entity *search(char *key)
{
	if (!rt.hash_map.buckets)
		return NULL;

	size_t h = hm_hash(key) % rt.hash_map.capacity;
	for (struct entity *e = rt.hash_map.buckets[h]; e; e = e->next)
		if (strcmp(e->key, key) == 0)
			return e;

	return NULL;
}

void hm_add(char *key, size_t start)
{
	if (!rt.hash_map.buckets) {
		rt.hash_map.capacity = 256;
		rt.hash_map.buckets  = calloc(rt.hash_map.capacity,
		                              sizeof(*rt.hash_map.buckets));
	}

	if (rt.hash_map.used >= rt.hash_map.capacity) {
		size_t nc = rt.hash_map.capacity * 2;
		struct entity **nb = calloc(nc, sizeof(*nb));
		for (size_t i = 0; i < rt.hash_map.capacity; ++i) {
			struct entity *e = rt.hash_map.buckets[i];
			while (e) {
				struct entity *nx = e->next;
				size_t h = hm_hash(e->key) % nc;
				e->next = nb[h];
				nb[h] = e;
				e = nx;
			}
		}
		free(rt.hash_map.buckets);
		rt.hash_map.buckets  = nb;
		rt.hash_map.capacity = nc;
	}

	size_t h = hm_hash(key) % rt.hash_map.capacity;
	for (struct entity *e = rt.hash_map.buckets[h]; e; e = e->next) {
		if (strcmp(e->key, key) == 0) {
			e->start = start;
			return;
		}
	}

	struct entity *e = malloc(sizeof(*e));
	e->key    = key;
	e->start  = start;
	e->nlines = 0;
	e->next   = rt.hash_map.buckets[h];
	rt.hash_map.buckets[h] = e;
	rt.hash_map.used++;

	rt.keys[rt.keys_n++] = key;
}

void split(void)
{
	char *buf = (char *)rt.arena.base;

	size_t n = 0;
	for (size_t i = 0; i < ARRAY_LEN(paths); ++i) {
		size_t off = rt.files[i].offset;
		size_t sz  = rt.files[i].size;
		if (sz == 0)
			continue;

		for (size_t j = 0; j < sz; ++j)
			if (buf[off + j] == '\n')
				++n;
		if (buf[off + sz - 1] != '\n')
			++n;
	}

	if (n == 0) {
		rt.lines   = NULL;
		rt.lines_n = 0;
		return;
	}

	rt.lines = malloc(n * sizeof(char *));

	size_t k = 0;
	for (size_t i = 0; i < ARRAY_LEN(paths); ++i) {
		size_t off = rt.files[i].offset;
		size_t sz  = rt.files[i].size;
		if (sz == 0)
			continue;

		char *p   = buf + off;
		char *end = p + sz;
		rt.lines[k++] = p;

		for (char *q = p; q < end; ++q) {
			if (*q == '\n') {
				*q = '\0';
				if (q + 1 < end)
					rt.lines[k++] = q + 1;
			}
		}
	}
	rt.lines_n = k;
}

static int cmp_key(const void *a, const void *b)
{
	const char *ka = *(const char *const *)a;
	const char *kb = *(const char *const *)b;

	return strcmp(kb, ka);
}

void sort_keys(void)
{
	if (rt.keys_n > 1)
		qsort(rt.keys, rt.keys_n, sizeof(*rt.keys), cmp_key);
}

static int pattern_match(const char *p, const char *s)
{
	if (*p == '\0')
		return *s == '\0';

	if (*p == '*') {
		const char *t = s;

		for (;;) {
			if (pattern_match(p + 1, t))
				return 1;
			if (*t == '\0' || *t == ':')
				return 0;
			++t;
		}
	}

	if (*p != *s)
		return 0;

	return pattern_match(p + 1, s + 1);
}

char **extract(const char *pattern, size_t *n)
{
	size_t count = 0;

	for (size_t i = 0; i < rt.keys_n; ++i)
		if (pattern_match(pattern, rt.keys[i]))
			++count;

	if (count == 0) {
		*n = 0;
		return NULL;
	}

	char **list = malloc(count * sizeof(*list));
	if (!list) {
		*n = 0;
		return NULL;
	}

	size_t j = 0;
	for (size_t i = 0; i < rt.keys_n; ++i)
		if (pattern_match(pattern, rt.keys[i]))
			list[j++] = rt.keys[i];

	*n = j;
	return list;
}
