/*
 * probe_offbits.c - target-side (armle-v7) proof of the QNX off_t ABI switch.
 *
 * Compiled twice with the BB10 NDK:
 *   qcc -Vgcc_ntoarmv7le ...                        -> __OFF_BITS__=32
 *   qcc -Vgcc_ntoarmv7le ... -D_FILE_OFFSET_BITS=64 -> __OFF_BITS__=64
 *
 * The build script disassembles the result and shows which libc symbols the
 * *same source* calls in each mode (readdir vs readdir64, ...).
 */
#include <dirent.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

/* Referenced by the build script through the assembly dump. */
int probe_off_bits   = __OFF_BITS__;
int probe_off_t_size = (int)sizeof(off_t);
int probe_dirent_size = (int)sizeof(struct dirent);
int probe_dirent_off_off = (int)offsetof(struct dirent, d_offset);
int probe_stat_size  = (int)sizeof(struct stat);
int probe_stat_st_size = (int)offsetof(struct stat, st_size);

void probe_calls(DIR *d, const char *path)
{
	struct stat st;
	FILE *f;

	(void)readdir(d);
	(void)stat(path, &st);
	(void)lseek(0, 0, SEEK_SET);
	(void)open(path, O_RDONLY);
	f = fopen(path, "r");
	if (f)
		(void)fclose(f);
}
