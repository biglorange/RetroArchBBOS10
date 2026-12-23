/*
 * scan_dir.c - minimal directory scan with the same shape as RetroArch's
 * libretro-common/file/retro_dirent.c + lists/dir_list.c path:
 *
 *     opendir(); while ((e = readdir(d))) { collect name }
 *
 * Build twice (see run-offbits-test.sh):
 *   gcc -m32                                 -> 32-bit dirent ABI   (like BB10 frontend)
 *   gcc -m32 -D_FILE_OFFSET_BITS=64          -> 32-bit + readdir64  (the fix)
 *   gcc -m64                                 -> 64-bit reference
 *
 * Exit status: number of directory entries seen after "." and "..".
 */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
	DIR *d;
	struct dirent *e;
	int total = 0;
	int real  = 0;
	int err;

	if (argc < 2)
	{
		fprintf(stderr, "usage: %s DIR\n", argv[0]);
		return 1;
	}

	errno = 0;
	d = opendir(argv[1]);
	if (!d)
	{
		fprintf(stderr, "opendir(%s) failed: %s\n", argv[1], strerror(errno));
		return 1;
	}

	while (1)
	{
		errno = 0;
		e     = readdir(d);
		if (!e)
		{
			err = errno;
			break;
		}
		total++;
		if (strcmp(e->d_name, ".") && strcmp(e->d_name, ".."))
			real++;
		printf("  [%02d] ino=%-12llu off=%-12lld %s\n", total,
				(unsigned long long)e->d_ino,
				(long long)e->d_off, e->d_name);
	}

	closedir(d);
	printf("entries_total=%d entries_real=%d last_errno=%d (%s)\n",
			total, real, err, err ? strerror(err) : "none");
	return real;
}
