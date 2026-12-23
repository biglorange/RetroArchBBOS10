/*
 * readdir_probe.c - list a directory and report exactly what readdir() did.
 *
 * Built twice for the device:
 *   probe32  (QNX default, 32-bit off_t)  -> models the shipped frontend
 *   probe64  (-D_FILE_OFFSET_BITS=64)     -> models the rebuilt frontend
 *
 * For every entry it prints d_ino and d_offset (composed from the _hi fields
 * when the 32-bit ABI is in use), and on NULL it prints errno so that
 * end-of-directory can be told apart from EOVERFLOW.
 */
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
	DIR *d;
	struct dirent *e;
	int n = 0;

	if (argc != 2)
	{
		fprintf(stderr, "usage: %s DIR\n", argv[0]);
		return 2;
	}

	printf("probe: __OFF_BITS__=%d sizeof(off_t)=%d sizeof(struct dirent)=%d\n",
			(int)__OFF_BITS__, (int)sizeof(off_t), (int)sizeof(struct dirent));

	errno = 0;
	d = opendir(argv[1]);
	if (!d)
	{
		printf("opendir failed: errno=%d (%s)\n", errno, strerror(errno));
		return 1;
	}

	for (;;)
	{
		unsigned long long ino, off;
		int err;

		errno = 0;
		e = readdir(d);
		if (!e)
		{
			err = errno;
			printf("%-40s entries=%d\n", "RESULT", n);
			printf("%-40s errno=%d (%s)\n", "END",
					err, err ? strerror(err) : "end of directory");
			closedir(d);
			return err ? 3 : 0;
		}

#if __OFF_BITS__ == 64
		ino = (unsigned long long)e->d_ino;
		off = (unsigned long long)e->d_offset;
#else
		ino = ((unsigned long long)e->d_ino_hi << 32) | (unsigned long)e->d_ino;
		off = ((unsigned long long)e->d_offset_hi << 32) | (unsigned long)e->d_offset;
#endif
		n++;
		printf("  [%02d] ino=%llu off=%llu %s\n", n, ino, off, e->d_name);
	}
}
