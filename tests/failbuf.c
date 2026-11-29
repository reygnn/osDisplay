/* failbuf.c - LD_PRELOAD for black-box tests: one of the calls behind a window's
 * buffer fails, the one FAILBUF names: memfd_create as on a kernel before 3.17,
 * ftruncate or a shared writable mmap as out of memory. Other mmaps, as malloc's
 * and fontconfig's, go through. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>

static int failing(const char *call)
{
	const char *f = getenv("FAILBUF");
	return f && !strcmp(f, call);
}

int memfd_create(const char *name, unsigned flags)
{
	static int (*real)(const char *, unsigned);
	if (failing("memfd_create")) {
		errno = ENOSYS;
		return -1;
	}
	if (!real)
		real = (int (*)(const char *, unsigned))dlsym(RTLD_NEXT, "memfd_create");
	return real(name, flags);
}

int ftruncate(int fd, off_t len)
{
	static int (*real)(int, off_t);
	if (failing("ftruncate")) {
		errno = ENOMEM;
		return -1;
	}
	if (!real)
		real = (int (*)(int, off_t))dlsym(RTLD_NEXT, "ftruncate");
	return real(fd, len);
}

int ftruncate64(int fd, off_t len)
{
	return ftruncate(fd, len);
}

void *mmap(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
	static void *(*real)(void *, size_t, int, int, int, off_t);
	if (failing("mmap") && (flags & MAP_SHARED) && (prot & PROT_WRITE)) {
		errno = ENOMEM;
		return MAP_FAILED;
	}
	if (!real)
		real = (void *(*)(void *, size_t, int, int, int, off_t))dlsym(RTLD_NEXT,
			"mmap");
	return real(addr, len, prot, flags, fd, off);
}

void *mmap64(void *addr, size_t len, int prot, int flags, int fd, off_t off)
{
	return mmap(addr, len, prot, flags, fd, off);
}
