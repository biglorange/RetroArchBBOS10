/*
 * offbits-fuse: a read-only directory whose entries carry inode numbers and
 * "next entry" offsets far above 2^32 (and above 2^31).
 *
 * Purpose: reproduce, on a real kernel + real libc, the failure mode of the
 * 32-bit dirent ABI (d_off / d_ino do not fit in 32 bits) that BB10/QNX hits
 * on FAT32 SD cards, and show that a 32-bit build with
 * -D_FILE_OFFSET_BITS=64 (readdir64) lists every entry.
 *
 * Build (see run-offbits-test.sh):
 *   gcc -O1 -Wall fuse_bigoff.c $(pkg-config --cflags --libs fuse3) -o fuse_bigoff
 */
#define FUSE_USE_VERSION 31

#include <fuse.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define BIG_INO_BASE  0x300000000ULL   /* > 2^32 */

/* Overridable at run time (hex or decimal) so one binary can serve as both
 * the control (small offsets) and the failing fixture (offsets > 2^32). */
static unsigned long long big_off_base = 0x200000000ULL;

static const char *g_names[] = {
	"gxcb_n.mrp",
	"中文测试.mrp",
	"game_a.jar",
	"game_b.jar",
	"probe_05.map",
	"probe_06.map",
	"probe_07.map",
	"probe_08.map",
};
#define NENT ((int)(sizeof(g_names) / sizeof(g_names[0])))

static int fs_getattr(const char *path, struct stat *st,
		struct fuse_file_info *fi)
{
	int i;
	(void)fi;
	memset(st, 0, sizeof(*st));

	if (!strcmp(path, "/"))
	{
		st->st_mode    = S_IFDIR | 0755;
		st->st_nlink   = 2;
		st->st_ino     = BIG_INO_BASE;
		st->st_size    = 4096;
		return 0;
	}

	for (i = 0; i < NENT; i++)
	{
		if (!strcmp(path + 1, g_names[i]))
		{
			st->st_mode  = S_IFREG | 0644;
			st->st_nlink = 1;
			st->st_ino   = BIG_INO_BASE + 1 + i;
			st->st_size  = 1024;
			return 0;
		}
	}
	return -ENOENT;
}

static int fs_readdir(const char *path, void *buf, fuse_fill_dir_t filler,
		off_t offset, struct fuse_file_info *fi,
		enum fuse_readdir_flags flags)
{
	int i;
	unsigned long long start = 0;
	struct stat st;

	(void)fi;
	(void)flags;

	if (strcmp(path, "/"))
		return -ENOENT;

	/* The kernel resumes at the last cookie it was given, so the incoming
	 * offset has to be honoured, otherwise ls loops forever. */
	if (offset > 0)
	{
		if ((unsigned long long)offset < big_off_base)
			start = 0;                        /* still in "." / ".." */
		else
			start = (unsigned long long)offset - big_off_base + 1;
	}

	if (offset == 0)
	{
		/* readdirplus needs a stat blob per entry (the kernel checks it). */
		memset(&st, 0, sizeof(st));
		st.st_mode  = S_IFDIR | 0755;
		st.st_ino   = BIG_INO_BASE;
		st.st_nlink = 2;
		if (filler(buf, ".", &st, (off_t)1, 0))
			return 0;
		if (filler(buf, "..", &st, (off_t)2, 0))
			return 0;
	}

	for (i = (int)start; i < NENT; i++)
	{
		memset(&st, 0, sizeof(st));
		st.st_mode  = S_IFREG | 0644;
		st.st_nlink = 1;
		st.st_ino   = BIG_INO_BASE + 1 + i;
		st.st_size  = 1024;
		/* Cookie for the next entry; deliberately > 2^32 by default. */
		if (filler(buf, g_names[i], &st, (off_t)(big_off_base + i), 0))
			break;
	}
	return 0;
}

static int fs_open(const char *path, struct fuse_file_info *fi)
{
	int i;
	(void)fi;
	if (!strcmp(path, "/"))
		return -EISDIR;
	for (i = 0; i < NENT; i++)
		if (!strcmp(path + 1, g_names[i]))
			return 0;
	return -ENOENT;
}

static int fs_read(const char *path, char *buf, size_t size, off_t off,
		struct fuse_file_info *fi)
{
	(void)path;
	(void)off;
	(void)fi;
	memset(buf, 'x', size);
	return (int)size;
}

static void *fs_init(struct fuse_conn_info *conn, struct fuse_config *cfg);

static const struct fuse_operations fs_ops = {
	.init    = fs_init,
	.getattr = fs_getattr,
	.readdir = fs_readdir,
	.open    = fs_open,
	.read    = fs_read,
};

static void *fs_init(struct fuse_conn_info *conn, struct fuse_config *cfg)
{
	const char *e;
	(void)cfg;
	if ((e = getenv("BIGOFF")) != NULL)
		big_off_base = strtoull(e, NULL, 0);
	if (getenv("NO_READDIRPLUS") != NULL)
		conn->want &= ~FUSE_CAP_READDIRPLUS;
	return NULL;
}

int main(int argc, char **argv)
{
	return fuse_main(argc, argv, &fs_ops, NULL);
}
