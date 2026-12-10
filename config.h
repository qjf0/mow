#ifndef CONFIG_H
#define CONFIG_H

static const char *paths[] = {
	"./test/test1",
	"./test/test2"
};

#define MOW_MODES(X) \
	X(test_list, "test-list", "list notes: keys | all")

#endif
