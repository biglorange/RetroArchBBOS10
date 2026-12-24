#ifdef NDEBUG
#undef NDEBUG
#endif
#include <boolean.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <assert.h>
#include "verbosity.h"
#include "defaults.h"
#include "file_path_special.h"
#include <libretro-common/include/file/file_path.h>
#include <string/stdstring.h>
#include "frontend/frontend_driver.h"
#include <bps/bps.h>

#define main platform_qnx_unused_main
#include "frontend/drivers/platform_qnx.c"
#undef main

struct defaults g_defaults;
static char g_shutdown_order[16];
static int g_shutdown_count;
int bps_initialize(void) { return 0; }
void bps_shutdown(void)
{
   if (g_shutdown_count < (int)sizeof(g_shutdown_order))
      g_shutdown_order[g_shutdown_count++] = 'B';
}
void gfx_ctx_qnx_platform_shutdown(void)
{
   if (g_shutdown_count < (int)sizeof(g_shutdown_order))
      g_shutdown_order[g_shutdown_count++] = 'S';
}
void verbosity_enable(void) {}
void RARCH_LOG(const char *fmt, ...) { (void)fmt; }
void RARCH_ERR(const char *fmt, ...) { (void)fmt; }
bool string_is_empty(const char *s) { return !s || !*s; }
bool path_file_exists(const char *path) { struct stat st; return stat(path, &st) == 0; }
bool path_mkdir(const char *dir) { (void)dir; return true; }
void fill_pathname_join(char *out_path, const char *dir, const char *path, size_t size) {
   if (!out_path || !size) return;
   if (!dir || !*dir) snprintf(out_path, size, "%s", path ? path : "");
   else if (dir[strlen(dir)-1] == '/') snprintf(out_path, size, "%s%s", dir, path ? path : "");
   else snprintf(out_path, size, "%s/%s", dir, path ? path : "");
}
const char *file_path_str(enum file_path_enum idx) {
   switch (idx) {
      case FILE_PATH_MAIN_CONFIG: return "retroarch.cfg";
      default: return "";
   }
}

static void write_file(const char *path, const char *text, mode_t mode)
{
   FILE *f = fopen(path, "wb");
   assert(f != NULL);
   fwrite(text, 1, strlen(text), f);
   fclose(f);
   assert(chmod(path, mode) == 0);
}
static void assert_file(const char *path, const char *text, mode_t mode)
{
   char buf[256]; FILE *f = fopen(path, "rb"); size_t n;
   assert(f != NULL);
   n = fread(buf, 1, sizeof(buf) - 1, f); fclose(f); buf[n] = 0;
   assert(strcmp(buf, text) == 0);
   if (mode) { struct stat st; assert(stat(path, &st) == 0); assert((st.st_mode & 0777) == mode); }
}

int main(void)
{
   char tmpl[] = "/tmp/ra_platform_test_XXXXXX";
   char base[PATH_MAX], cwd[PATH_MAX], p[PATH_MAX];
   assert(mkdtemp(tmpl) != NULL);
   snprintf(base, sizeof(base), "%s/cwd with space;and$meta", tmpl);
   assert(mkdir(base, 0755) == 0);
   {
      char q[PATH_MAX];
      snprintf(q, sizeof(q), "%s/app", base); assert(mkdir(q,0755)==0);
      snprintf(q, sizeof(q), "%s/app/native", base); assert(mkdir(q,0755)==0);
      snprintf(q, sizeof(q), "%s/app/native/assets", base); assert(mkdir(q,0755)==0);
      snprintf(q, sizeof(q), "%s/app/native/assets/sub", base); assert(mkdir(q,0755)==0);
   }
   snprintf(p, sizeof(p), "%s/app/native/assets/hello.txt", base);
   write_file(p, "hello asset\n", 0644);
   snprintf(p, sizeof(p), "%s/app/native/assets/run.sh", base);
   write_file(p, "#!/bin/sh\necho ok\n", 0755);
   snprintf(p, sizeof(p), "%s/app/native/assets/sub/child.txt", base);
   write_file(p, "nested\n", 0640);
   snprintf(p, sizeof(p), "%s/app/native/assets/link.txt", base);
   assert(symlink("hello.txt", p) == 0);

   assert(chdir(base) == 0);
   assert(getcwd(cwd, sizeof(cwd)) != NULL);
   /* Pre-existing destination symlink must not redirect the copy outside data/. */
   {
      char d[PATH_MAX], outside[PATH_MAX];
      snprintf(d, sizeof(d), "%s/data", base); assert(mkdir(d, 0755) == 0);
      snprintf(outside, sizeof(outside), "%s/outside-sentinel.txt", base);
      write_file(outside, "DO NOT OVERWRITE\n", 0600);
      snprintf(p, sizeof(p), "%s/data/hello.txt", base);
      assert(symlink(outside, p) == 0);
   }
   /* Tiny output buffers must report truncation instead of silently cutting paths. */
   {
      char small[4];
      assert(!qnx_path_join(small, sizeof(small), base, "hello.txt"));
   }
   frontend_qnx_get_environment_settings(NULL, NULL, NULL, NULL);

   {
      struct stat st;
      char outside[PATH_MAX];
      snprintf(outside, sizeof(outside), "%s/outside-sentinel.txt", base);
      assert_file(outside, "DO NOT OVERWRITE\n", 0600);
      snprintf(p, sizeof(p), "%s/data/hello.txt", base);
      assert(lstat(p, &st) == 0 && S_ISREG(st.st_mode));
   }
   snprintf(p, sizeof(p), "%s/data/hello.txt", base); assert_file(p, "hello asset\n", 0644);
   snprintf(p, sizeof(p), "%s/data/run.sh", base); assert_file(p, "#!/bin/sh\necho ok\n", 0755);
   snprintf(p, sizeof(p), "%s/data/sub/child.txt", base); assert_file(p, "nested\n", 0640);
   {
      char link[PATH_MAX], target[PATH_MAX]; ssize_t n;
      snprintf(link, sizeof(link), "%s/data/link.txt", base);
      n = readlink(link, target, sizeof(target)-1);
      assert(n > 0); target[n] = 0; assert(strcmp(target, "hello.txt") == 0);
   }
   /* paths must be derived from cwd, no shell execution */
   assert(strstr(g_defaults.dir.core, "data/cores") != NULL);
   assert(strstr(g_defaults.dir.sram, "shared/misc/retroarch/saves") != NULL);
   assert(strstr(g_defaults.path.config, "shared/misc/retroarch/retroarch.cfg") != NULL);
   /* second call must skip because data/assets exists? if not source has no assets; just verify idempotent */
   frontend_qnx_get_environment_settings(NULL, NULL, NULL, NULL);
   snprintf(p, sizeof(p), "%s/data/hello.txt", base); assert_file(p, "hello asset\n", 0644);
   /* Final app shutdown must release Screen/Navigator state before bps_shutdown. */
   g_shutdown_count = 0;
   frontend_qnx_shutdown(false);
   assert(g_shutdown_count == 2);
   assert(g_shutdown_order[0] == 'S' && g_shutdown_order[1] == 'B');
   {
      char cmd[PATH_MAX + 32];
      snprintf(cmd, sizeof(cmd), "rm -rf -- '%s'", tmpl);
      (void)system(cmd);
   }
   puts("PLATFORM_QNX_REGRESSION_PASS");
   return 0;
}
