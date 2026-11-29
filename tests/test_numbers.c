/* test_numbers.c - the bars from /proc/stat and /proc/meminfo, and OSD_INTERVAL:
 * make check. A /proc of its own in a temporary directory, real files. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "numbers.h"

static int failures, checks;

#define CHECK(c) do { checks++; if (!(c)) { failures++; \
	fprintf(stderr, "%s:%d: FAIL: %s\n", __FILE__, __LINE__, #c); } } while (0)

static char dir[] = "/tmp/test_numbers.XXXXXX";

static void put(const char *name, const char *fmt, ...)
{
	char path[256];
	snprintf(path, sizeof path, "%s/%s", dir, name);
	FILE *f = fopen(path, "w");
	if (!f) {
		perror(path);
		exit(2);
	}
	va_list ap;
	va_start(ap, fmt);
	vfprintf(f, fmt, ap);
	va_end(ap);
	fclose(f);
}

static void drop(const char *name)
{
	char path[256];
	snprintf(path, sizeof path, "%s/%s", dir, name);
	unlink(path);
}

/* A cpuN line with busy jiffies spread over user, nice, system, irq, softirq and
 * steal, idle ones over idle and iowait, and guest repeating user as the kernel
 * does: a field counted wrongly moves the result. */
static void cpu_line(char *out, size_t size, int num, unsigned busy, unsigned idle)
{
	unsigned b = busy / 6, i = idle / 2;
	snprintf(out, size, "cpu%d %u %u %u %u %u %u %u %u %u 0\n", num,
		busy - 5 * b, b, b, i, idle - i, b, b, b, busy - 5 * b);
}

/* stat with one "busy idle" pair per core, NULL for one that is offline, and the
 * lines around them the parser must skip. */
static void set_stat(int n, const unsigned (*pairs)[2])
{
	char body[16384] = "cpu  9 9 9 9 9 9 9 9 0 0\n";
	char line[128];
	for (int i = 0; i < n; i++) {
		if (!pairs[i][0] && !pairs[i][1])
			continue;
		cpu_line(line, sizeof line, i, pairs[i][0], pairs[i][1]);
		strcat(body, line);
	}
	/* a long intr line, longer than any fixed buffer */
	strcat(body, "intr 1");
	for (int i = 0; i < 1500; i++)
		strcat(body, " 0");
	strcat(body, "\nctxt 5\nbtime 1\ncpufreq 7\n");
	put("stat", "%s", body);
}

#define STAT(...) do { const unsigned p_[][2] = { __VA_ARGS__ }; \
	set_stat((int)(sizeof p_ / sizeof p_[0]), p_); } while (0)
#define OFF { 0, 0 }

static struct numbers fresh(void)
{
	return (struct numbers){ .proc = dir, .bar_max = 100 };
}

static void test_bar(void)
{
	CHECK(bar_height(0, 0, 100) == 0);
	CHECK(bar_height(5, 0, 100) == 0);
	CHECK(bar_height(0, 10, 100) == 0);
	CHECK(bar_height(10, 10, 100) == 100);
	CHECK(bar_height(11, 10, 100) == 100);          /* more than the whole: full */
	CHECK(bar_height(1, 3, 100) == 33);
	CHECK(bar_height(2, 3, 100) == 67);              /* rounded, not cut */
	CHECK(bar_height(1, 200, 100) == 1);             /* half a pixel rounds up */
	CHECK(bar_height(1, 201, 100) == 0);
	CHECK(bar_height(1, 2, 1) == 1);
	/* jiffies of a machine up for decades */
	CHECK(bar_height(UINT64_C(1) << 50, UINT64_C(1) << 51, 4096) == 2048);
}

static void test_cores(void)
{
	struct numbers n = fresh();
	put("meminfo", "MemTotal: 4 kB\nMemAvailable: 4 kB\n");

	/* The first sample is the average since boot. */
	STAT({ 0, 1000 }, { 1000, 0 }, { 500, 500 }, { 250, 750 });
	numbers_sample(&n);
	CHECK(n.ncores == 4 && n.changed);
	CHECK(n.cores[0].h == 0 && n.cores[1].h == 100);
	CHECK(n.cores[2].h == 50 && n.cores[3].h == 25);

	/* Then what changed since. */
	n.changed = 0;
	STAT({ 1000, 1000 }, { 1000, 1000 }, { 1250, 750 }, { 260, 840 });
	numbers_sample(&n);
	CHECK(n.changed);
	CHECK(n.cores[0].h == 100 && n.cores[1].h == 0);
	CHECK(n.cores[2].h == 75 && n.cores[3].h == 10);

	/* Nothing new: the bars stay, and nothing changed. */
	n.changed = 0;
	numbers_sample(&n);
	CHECK(!n.changed);
	CHECK(n.cores[0].h == 100 && n.cores[2].h == 75);

	/* Idle and iowait stepping back a little is no new load, nor is busy time
	 * stepping back while the total grows. */
	STAT({ 1000, 1000 }, { 1000, 990 }, { 1240, 770 }, { 260, 840 });
	numbers_sample(&n);
	CHECK(n.cores[1].h == 0 && n.cores[2].h == 75);

	/* Offline: an empty bar, the count of cores stays. Back again: a baseline,
	 * still empty, not the 30 % since it went, then the load since. */
	n.changed = 0;
	STAT(OFF, { 1000, 990 }, { 1240, 770 }, { 260, 840 });
	numbers_sample(&n);
	CHECK(n.changed && n.ncores == 4 && n.cores[0].h == 0 && !n.cores[0].seen);
	STAT({ 1300, 1700 }, { 1000, 990 }, { 1240, 770 }, { 260, 840 });
	numbers_sample(&n);
	CHECK(n.cores[0].h == 0 && n.cores[0].seen);
	STAT({ 1400, 1800 }, { 1000, 990 }, { 1240, 770 }, { 260, 840 });
	numbers_sample(&n);
	CHECK(n.cores[0].h == 50);

	/* A core new after the start starts from a baseline too; the gap before it
	 * is an empty bar. */
	n.changed = 0;
	STAT({ 1400, 1800 }, { 1000, 990 }, { 1240, 770 }, { 260, 840 }, OFF, { 100, 0 });
	numbers_sample(&n);
	CHECK(n.changed && n.ncores == 6);
	CHECK(n.cores[4].h == 0 && !n.cores[4].seen && n.cores[5].h == 0);
	STAT({ 1400, 1800 }, { 1000, 990 }, { 1240, 770 }, { 260, 840 }, OFF, { 200, 0 });
	numbers_sample(&n);
	CHECK(n.cores[5].h == 100);

	/* Fewer cores: the count stays, the bars empty. */
	STAT({ 1400, 1800 });
	numbers_sample(&n);
	CHECK(n.ncores == 6 && n.cores[1].h == 0 && n.cores[5].h == 0);
	numbers_free(&n);
	CHECK(!n.cores && !n.ncores);
}

static void test_odd_lines(void)
{
	struct numbers n = fresh();
	put("meminfo", "");
	/* Beyond MAX_CORES, negative, no number and the total line: skipped. A
	 * line with fewer fields counts what is there. */
	put("stat", "cpu 5 5 5 5\ncpu%d 1 0 0 0\ncpu-1 1 0 0 0\ncpux 1 0 0 0\n"
		"cpu0 30 0 0 70\n", MAX_CORES);
	numbers_sample(&n);
	CHECK(n.ncores == 1 && n.cores[0].h == 30);
	put("stat", "cpu%d 1 0 0 0\ncpu0 30 0 0 70\n", MAX_CORES - 1);
	numbers_sample(&n);
	CHECK(n.ncores == MAX_CORES && n.cores[MAX_CORES - 1].h == 0);
	numbers_free(&n);

	/* An empty stat: no cores, no bars. */
	n = fresh();
	put("stat", "");
	numbers_sample(&n);
	CHECK(n.ncores == 0 && !n.changed);
	numbers_free(&n);
}

static void test_memory(void)
{
	struct numbers n = fresh();
	put("stat", "cpu0 0 0 0 1\n");

	/* The cache the kernel can drop is free memory. No swap: no bar for it. */
	put("meminfo", "MemTotal: 4000 kB\nMemFree: 1 kB\nMemAvailable: 3000 kB\n"
		"Cached: 2999 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB\n");
	numbers_sample(&n);
	CHECK(n.mem_h == 25 && n.swap_h == 0 && !n.have_swap);

	/* Swap once there gets its bar, and keeps it when it goes. */
	n.changed = 0;
	put("meminfo", "MemTotal: 4000 kB\nMemAvailable: 3000 kB\n"
		"SwapTotal: 2000 kB\nSwapFree: 500 kB\n");
	numbers_sample(&n);
	CHECK(n.changed && n.have_swap && n.swap_h == 75 && n.mem_h == 25);
	put("meminfo", "MemTotal: 4000 kB\nMemAvailable: 3000 kB\n"
		"SwapTotal: 0 kB\nSwapFree: 0 kB\n");
	numbers_sample(&n);
	CHECK(n.have_swap && n.swap_h == 0);

	/* More available than there is, as a racy read can give: empty, not
	 * wrapped round to full. */
	put("meminfo", "MemTotal: 4000 kB\nMemAvailable: 5000 kB\n");
	numbers_sample(&n);
	CHECK(n.mem_h == 0);

	/* Without MemAvailable memory shows as full: a decision, see CAVEATS.md. */
	put("meminfo", "MemTotal: 4000 kB\nMemFree: 3000 kB\n");
	numbers_sample(&n);
	CHECK(n.mem_h == 100);

	/* No MemTotal: an empty bar, not a division by 0. */
	put("meminfo", "MemAvailable: 5 kB\n");
	numbers_sample(&n);
	CHECK(n.mem_h == 0);
	numbers_free(&n);
}

/* stderr into a file of the test's own, to read the warnings back. */
static int saved_err = -1;

static void err_begin(void)
{
	char log[256];
	snprintf(log, sizeof log, "%s/err", dir);
	int fd = open(log, O_WRONLY | O_CREAT | O_TRUNC, 0600);
	saved_err = dup(2);
	if (fd < 0 || saved_err < 0 || dup2(fd, 2) < 0)
		exit(2);
	close(fd);
}

static void err_end(char *buf, size_t size)
{
	fflush(stderr);
	dup2(saved_err, 2);
	close(saved_err);
	char log[256];
	snprintf(log, sizeof log, "%s/err", dir);
	FILE *f = fopen(log, "r");
	size_t len = f ? fread(buf, 1, size - 1, f) : 0;
	buf[len] = 0;
	if (f)
		fclose(f);
	unlink(log);
}

/* A file that cannot be read keeps its bars and warns once. */
static void test_unreadable(void)
{
	struct numbers n = fresh();
	put("stat", "cpu0 30 0 0 70\n");
	put("meminfo", "MemTotal: 4000 kB\nMemAvailable: 1000 kB\n");
	numbers_sample(&n);
	CHECK(n.cores[0].h == 30 && n.mem_h == 75);

	static char buf[3 * PATH_MAX], want[1024];   /* the long path goes in it twice */
	err_begin();
	drop("stat");
	drop("meminfo");
	n.changed = 0;
	for (int i = 0; i < 3; i++)
		numbers_sample(&n);
	err_end(buf, sizeof buf);
	CHECK(!n.changed && n.cores[0].h == 30 && n.mem_h == 75);
	snprintf(want, sizeof want, "osDisplay: cannot read %s/stat: No such file or "
		"directory\nosDisplay: cannot read %s/meminfo: No such file or directory\n",
		dir, dir);
	CHECK(!strcmp(buf, want));

	/* Back again: the bars follow. */
	put("stat", "cpu0 130 0 0 70\n");
	put("meminfo", "MemTotal: 4000 kB\nMemAvailable: 3000 kB\n");
	numbers_sample(&n);
	CHECK(n.cores[0].h == 100 && n.mem_h == 25);
	numbers_free(&n);

	/* An OSD_PROC too long for a path says so, not some errno left over. */
	static char longdir[PATH_MAX + 2];
	memset(longdir, 'x', PATH_MAX);
	n = (struct numbers){ .proc = longdir, .bar_max = 100 };
	errno = 0;
	err_begin();
	numbers_sample(&n);
	err_end(buf, sizeof buf);
	CHECK(strstr(buf, "/stat: File name too long\n"));
	CHECK(strstr(buf, "/meminfo: File name too long\n"));
	numbers_free(&n);
}

static void test_interval(void)
{
	int ms = 7;
	CHECK(parse_interval("100", &ms) == 0 && ms == 100);
	CHECK(parse_interval("3600000", &ms) == 0 && ms == 3600000);
	CHECK(parse_interval("1000", &ms) == 0 && ms == 1000);
	ms = 7;
	CHECK(parse_interval("99", &ms) == -1 && ms == 7);
	CHECK(parse_interval("3600001", &ms) == -1 && ms == 7);
	CHECK(parse_interval("0", &ms) == -1);
	CHECK(parse_interval("-500", &ms) == -1);
	CHECK(parse_interval("", &ms) == -1);
	CHECK(parse_interval(" ", &ms) == -1);
	CHECK(parse_interval(" 500", &ms) == 0 && ms == 500);   /* as strtol reads it */
	ms = 7;
	CHECK(parse_interval("500ms", &ms) == -1);
	CHECK(parse_interval("abc", &ms) == -1);
	CHECK(parse_interval("99999999999999999999999", &ms) == -1);
	CHECK(ms == 7);
}

int main(void)
{
	if (!mkdtemp(dir)) {
		perror("mkdtemp");
		return 2;
	}
	test_bar();
	test_cores();
	test_odd_lines();
	test_memory();
	test_unreadable();
	test_interval();
	drop("stat");
	drop("meminfo");
	rmdir(dir);
	printf("%d checks, %d failed\n", checks, failures);
	return failures != 0;
}
