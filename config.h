#ifndef CONFIG_H
#define CONFIG_H

static const char *paths[] = {
	"./test/test1",
	"./test/test2",
	"./test/test3"
};

#define MOW_MODES(X) \
	X(todo, "todo", "...")

#endif
