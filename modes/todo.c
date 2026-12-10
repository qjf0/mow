#define _DEFAULT_SOURCE

#include "../mow.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#define SEL   "\033[1;30;47m"
#define BOLD  "\033[1m"
#define DIM   "\033[2m"
#define RESET "\033[0m"

struct state {
	char **keys;
	size_t n;
	size_t sel;
	size_t ltop;
	int focus;
	size_t rcur;
	size_t rtop;
};

static struct termios orig;
static int active;

static void cleanup(void)
{
	static const char leave[] = "\033[0m\033[?25h\033[?7h\033[?1049l";

	if (!active)
		return;

	active = 0;
	fflush(stdout);
	(void)write(STDOUT_FILENO, leave, sizeof(leave) - 1);
	tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig);
}

static void on_winch(int sig)
{
	(void)sig;
}

static const char *disp_key(const char *key)
{
	const char *p = strchr(key, ':');

	return p ? p + 1 : key;
}

static size_t body_len(const struct entity *e)
{
	size_t n = e->nlines;

	while (n > 0 && rt.lines[e->start + n - 1][0] == '\0')
		--n;

	return n;
}

static size_t content_n(const struct state *s)
{
	if (s->n == 0)
		return 0;

	struct entity *e = search(s->keys[s->sel]);

	return e ? body_len(e) : 0;
}

static void draw(struct state *s)
{
	struct winsize ws;
	int rows = 24;
	int cols = 80;

	if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
		if (ws.ws_row > 0)
			rows = ws.ws_row;
		if (ws.ws_col > 0)
			cols = ws.ws_col;
	}

	if (rows < 2)
		rows = 2;
	if (cols < 8)
		cols = 8;

	int list_h = rows;
	int content_h = list_h - 1;
	if (content_h < 0)
		content_h = 0;

	size_t lw = 0;
	for (size_t i = 0; i < s->n; ++i) {
		size_t len = strlen(disp_key(s->keys[i]));
		if (len > lw)
			lw = len;
	}

	lw += 2;
	if (lw < 10)
		lw = 10;
	if (lw > (size_t)cols / 2)
		lw = (size_t)cols / 2;
	if (lw > (size_t)cols - 2)
		lw = (size_t)cols - 2;

	if (s->sel < s->ltop)
		s->ltop = s->sel;
	if (s->sel >= s->ltop + (size_t)list_h)
		s->ltop = s->sel - (size_t)list_h + 1;

	struct entity *e = s->n ? search(s->keys[s->sel]) : NULL;
	size_t rn = e ? body_len(e) : 0;

	if (rn > 0 && content_h > 0) {
		if (s->rcur < s->rtop)
			s->rtop = s->rcur;
		if (s->rcur >= s->rtop + (size_t)content_h)
			s->rtop = s->rcur - (size_t)content_h + 1;
	} else {
		s->rtop = 0;
	}

	size_t rx = lw + 2;

	printf("\033[H");

	for (int r = 0; r < list_h; ++r) {
		size_t i = s->ltop + (size_t)r;

		if (i < s->n) {
			const char *key = disp_key(s->keys[i]);
			size_t len = strlen(key);

			if (i == s->sel)
				printf(SEL);
			else
				printf(DIM);
			printf("%.*s", (int)(len > lw ? lw : len), key);
			for (size_t k = len < lw ? len : lw; k < lw; ++k)
				putchar(' ');
			printf(RESET);
		} else {
			for (size_t k = 0; k < lw; ++k)
				putchar(' ');
		}

		printf(DIM " " RESET " ");

		if (r == 0) {
			if (e && rx < (size_t)cols) {
				size_t max = (size_t)cols - rx;
				size_t len = strlen(s->keys[s->sel]);

				printf(BOLD "%.*s" RESET,
				       (int)(len > max ? max : len),
				       s->keys[s->sel]);
			} else if (s->n == 0 && rx < (size_t)cols) {
				printf(DIM "no todo notes" RESET);
			}
		} else if (e && rx < (size_t)cols) {
			size_t j = s->rtop + (size_t)(r - 1);

			if (j < rn) {
				const char *line = rt.lines[e->start + j];
				size_t len = strlen(line);
				size_t max = (size_t)cols - rx;
				int cur = s->focus && j == s->rcur;

				if (cur)
					printf(SEL);
				printf("%.*s", (int)(len > max ? max : len), line);
				if (cur)
					for (size_t k = len < max ? len : max; k < max; ++k)
						putchar(' ');
				if (cur)
					printf(RESET);
			}
		}

		printf("\033[K");
		if (r + 1 < list_h)
			putchar('\n');
	}

	fflush(stdout);
}

int mode_todo(int argc, char **argv)
{
	(void)argc;
	(void)argv;

	if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO)) {
		fprintf(stderr, "todo: not a terminal\n");
		return 1;
	}

	struct state s = {0};
	s.keys = extract("todo:*", &s.n);

	if (tcgetattr(STDIN_FILENO, &orig) != 0) {
		fprintf(stderr, "todo: tcgetattr: %s\n", strerror(errno));
		free(s.keys);
		return 1;
	}

	struct termios raw = orig;
	raw.c_lflag &= ~(ICANON | ECHO | ISIG);
	raw.c_iflag &= ~(ICRNL | IXON);
	raw.c_cc[VMIN] = 1;
	raw.c_cc[VTIME] = 0;

	if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) != 0) {
		fprintf(stderr, "todo: tcsetattr: %s\n", strerror(errno));
		free(s.keys);
		return 1;
	}

	active = 1;
	atexit(cleanup);

	struct sigaction sa;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_winch;
	sigaction(SIGWINCH, &sa, NULL);

	setvbuf(stdout, NULL, _IOFBF, 1 << 16);

	static const char enter[] = "\033[?1049h\033[?25l\033[?7l\033[2J";
	(void)write(STDOUT_FILENO, enter, sizeof(enter) - 1);

	int running = 1;
	while (running) {
		draw(&s);

		unsigned char c;
		ssize_t got = read(STDIN_FILENO, &c, 1);

		if (got < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (got == 0)
			break;

		switch (c) {
		case 'q':
		case 'Q':
		case 3:
		case 4:
			running = 0;
			break;
		case 'h':
			s.focus = 0;
			break;
		case 'l':
			s.focus = 1;
			break;
		case 'j':
			if (s.focus == 0) {
				if (s.sel + 1 < s.n)
					++s.sel;
				s.rcur = 0;
				s.rtop = 0;
			} else if (s.rcur + 1 < content_n(&s)) {
				++s.rcur;
			}
			break;
		case 'k':
			if (s.focus == 0) {
				if (s.sel > 0)
					--s.sel;
				s.rcur = 0;
				s.rtop = 0;
			} else if (s.rcur > 0) {
				--s.rcur;
			}
			break;
		case 'g':
			if (s.focus == 0)
				s.sel = 0;
			else
				s.rcur = 0;
			break;
		case 'G':
			if (s.focus == 0) {
				if (s.n)
					s.sel = s.n - 1;
			} else {
				size_t n = content_n(&s);
				if (n)
					s.rcur = n - 1;
			}
			break;
		}
	}

	cleanup();
	free(s.keys);

	return 0;
}
