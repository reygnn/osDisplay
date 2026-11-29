/* numbers.h - what osDisplay's bars show, read from /proc, without Wayland.
 * test_numbers checks it. */
#ifndef NUMBERS_H
#define NUMBERS_H

#include <stdint.h>

#define MAX_CORES 4096  /* far beyond what fits on a screen */

struct core {
	uint64_t busy, total;   /* the last sample, since boot; 0: no baseline */
	int seen;               /* in the last sample: not offline */
	int h;                  /* the bar's height in surface pixels */
};

struct numbers {
	const char *proc;       /* the directory with stat and meminfo */
	int bar_max;            /* a full bar's height, at least 1 */
	struct core *cores;
	int ncores;             /* the most there ever were: the window never shrinks */
	int mem_h, swap_h;      /* bar heights */
	int have_swap;          /* swap was there once: its bar stays */
	int changed;            /* a bar or the number of bars moved; the caller clears it */
	int sampled;            /* stat was read once */
	int warned_stat, warned_mem;
};

/* part of whole as a bar of at most bar_max, rounded; 0 for nothing at all. */
int bar_height(uint64_t part, uint64_t whole, int bar_max);

/* The cpuN lines of proc/stat into n's cores, then proc/meminfo into the memory
 * and swap bars. A file that cannot be read leaves its bars, with one warning on
 * stderr. */
void numbers_sample(struct numbers *n);

void numbers_free(struct numbers *n);

/* OSD_INTERVAL: milliseconds from 100 to 3600000, nothing after the number. 0 and
 * *ms set, or -1 and *ms untouched. */
int parse_interval(const char *s, int *ms);

#endif
