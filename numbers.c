/* numbers.c - what osDisplay's bars show, read from /proc. */
#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "numbers.h"

#define MIN(a, b) ((a) < (b) ? (a) : (b))

static FILE *proc_open(const struct numbers *n, const char *name)
{
	char path[PATH_MAX];
	if ((size_t)snprintf(path, sizeof path, "%s/%s", n->proc, name) >= sizeof path) {
		errno = ENAMETOOLONG;
		return NULL;
	}
	return fopen(path, "r");
}

int bar_height(uint64_t part, uint64_t whole, int bar_max)
{
	if (!whole)
		return 0;
	part = MIN(part, whole);
	/* part * bar_max overflows only past 2^64 / 4096 jiffies, 140 million years */
	return (int)((part * (uint64_t)bar_max + whole / 2) / whole);
}

static void set_h(struct numbers *n, int *h, int v)
{
	if (*h != v) {
		*h = v;
		n->changed = 1;
	}
}

/* The load is what changed since the last sample. The very first sample shows the
 * average since boot, so the window does not start empty; a core that comes or
 * comes back later starts from a baseline instead, as its counters stood still
 * while it was offline. */
static void read_stat(struct numbers *n)
{
	FILE *f = proc_open(n, "stat");
	if (!f) {
		if (!n->warned_stat++)
			fprintf(stderr, "osDisplay: cannot read %s/stat: %s\n", n->proc,
				strerror(errno));
		return;
	}
	for (int i = 0; i < n->ncores; i++)
		n->cores[i].seen = 0;
	char *line = NULL;      /* the intr line can be long */
	size_t cap = 0;
	while (getline(&line, &cap, f) > 0) {
		if (strncmp(line, "cpu", 3) || !isdigit((unsigned char)line[3]))
			continue;
		char *p;
		long num = strtol(line + 3, &p, 10);
		if (num < 0 || num >= MAX_CORES)
			continue;
		/* user nice system idle iowait irq softirq steal; guest is in user. */
		uint64_t v[8] = { 0 }, total = 0;
		for (int i = 0; i < 8; i++) {
			v[i] = strtoull(p, &p, 10);
			total += v[i];
		}
		uint64_t busy = total - v[3] - v[4];
		if (num >= n->ncores) {
			struct core *c = realloc(n->cores, (num + 1) * sizeof *c);
			if (!c)
				continue;
			memset(c + n->ncores, 0, (num + 1 - n->ncores) * sizeof *c);
			n->cores = c;
			n->ncores = num + 1;
			n->changed = 1;
		}
		struct core *c = &n->cores[num];
		/* Otherwise the bar stays. Linux never resets these counters, but idle
		 * and iowait are read one after the other and can step back a little
		 * when a task leaves iowait in between: that is no new load. Without a
		 * baseline (total 0) only the very first sample draws. */
		if ((c->total || !n->sampled) && total > c->total && busy >= c->busy)
			set_h(n, &c->h, bar_height(busy - c->busy, total - c->total,
				n->bar_max));
		c->busy = busy;
		c->total = total;
		c->seen = 1;
	}
	free(line);
	fclose(f);
	n->sampled = 1;
	for (int i = 0; i < n->ncores; i++)
		if (!n->cores[i].seen) {
			/* Offline: an empty bar, and the next sample starts afresh. */
			n->cores[i].busy = n->cores[i].total = 0;
			set_h(n, &n->cores[i].h, 0);
		}
}

/* Memory in use is what MemAvailable does not count: the cache it can drop is free. */
static void read_meminfo(struct numbers *n)
{
	FILE *f = proc_open(n, "meminfo");
	if (!f) {
		if (!n->warned_mem++)
			fprintf(stderr, "osDisplay: cannot read %s/meminfo: %s\n", n->proc,
				strerror(errno));
		return;
	}
	uint64_t total = 0, avail = 0, stotal = 0, sfree = 0;
	char line[256];
	while (fgets(line, sizeof line, f)) {
		unsigned long long v;
		if (sscanf(line, "MemTotal: %llu", &v) == 1)
			total = v;
		else if (sscanf(line, "MemAvailable: %llu", &v) == 1)
			avail = v;
		else if (sscanf(line, "SwapTotal: %llu", &v) == 1)
			stotal = v;
		else if (sscanf(line, "SwapFree: %llu", &v) == 1)
			sfree = v;
	}
	fclose(f);
	set_h(n, &n->mem_h, bar_height(total - MIN(avail, total), total, n->bar_max));
	set_h(n, &n->swap_h, bar_height(stotal - MIN(sfree, stotal), stotal, n->bar_max));
	if (stotal && !n->have_swap) {
		n->have_swap = 1;
		n->changed = 1;
	}
}

void numbers_sample(struct numbers *n)
{
	read_stat(n);
	read_meminfo(n);
}

void numbers_free(struct numbers *n)
{
	free(n->cores);
	n->cores = NULL;
	n->ncores = 0;
}

int parse_interval(const char *s, int *ms)
{
	char *end;
	long v = strtol(s, &end, 10);   /* no digits is 0, too big LONG_MAX: both out */
	if (*end || v < 100 || v > 3600000)
		return -1;
	*ms = (int)v;
	return 0;
}
