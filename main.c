/* mow alpha 0.0.1 */
#include <sys/stat.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#define ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))

static const char *paths[] = {
	"./test/test-doc-1",
	"./test/test-doc-2"
};

struct entity {
	char *key;
	size_t start;
	size_t nlines;

	struct entity *next;
};

struct {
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
} rt;

size_t total_size(void);
void load_files(void);
void init(void);
static size_t hm_hash(const char *s);
struct entity *search(char *key);
static void hm_add(char *key, size_t start);
static void split(void);
void parse(void);
void quit(void);

void debug(void)
{
	for (size_t i = 0; i < rt.keys_n; ++i)
		printf("%s\n", rt.keys[i]);

	printf("\n");

	for (size_t i = 0; i < rt.keys_n; ++i) {
		char *key = rt.keys[i];
		printf("%s\n", key);
		struct entity *cur = search(key);
		for (size_t j = 0; j < cur->nlines; ++j)
			printf("%s\n", rt.lines[cur->start + j]);
	}
}

int main(void)
{
	init();
	parse();
	debug();
	quit();
	return 0;
}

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

void init(void)
{
	rt.arena.capacity = total_size();
	rt.arena.base     = malloc(rt.arena.capacity);
	rt.arena.used     = 0;
	load_files();
}

static size_t hm_hash(const char *s)
{
	size_t h = 1469598103934665603ULL;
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

static void hm_add(char *key, size_t start)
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

static void split(void)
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
