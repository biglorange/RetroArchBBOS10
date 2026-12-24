/* RetroArch - A frontend for libretro.
 * Copyright (C) 2010-2014 - Hans-Kristian Arntzen
 * Copyright (C) 2011-2016 - Daniel De Matteis
 *
 * RetroArch is free software: you can redistribute it and/or modify it under the terms
 * of the GNU General Public License as published by the Free Software Found-
 * ation, either version 3 of the License, or (at your option) any later version.
 *
 * RetroArch is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
 * without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR
 * PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with RetroArch.
 * If not, see <http://www.gnu.org/licenses/>.
 */

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <libgen.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <boolean.h>

#include <bps/bps.h>
#include <packageinfo.h>

#include "../../defaults.h"
#include "../../dynamic.h"
#include "../../verbosity.h"

/* Releases application-lifetime Screen/Navigator resources after all driver
 * EGL resources have been torn down (implemented in qnx_ctx.c). */
void gfx_ctx_qnx_platform_shutdown(void);

static bool qnx_path_join(char *out, size_t size,
      const char *base, const char *name)
{
   int len;
   size_t base_len;

   if (!out || !size || !base || !name)
      return false;

   base_len = strlen(base);
   if (!base_len)
      len = snprintf(out, size, "%s", name);
   else if (base[base_len - 1] == '/')
      len = snprintf(out, size, "%s%s", base, name);
   else
      len = snprintf(out, size, "%s/%s", base, name);

   return len >= 0 && (size_t)len < size;
}

static bool qnx_copy_file(const char *src, const char *dst, mode_t mode)
{
   int in_fd  = -1;
   int out_fd = -1;
   bool ok    = false;
   bool created = false;
   char buf[16384];

   in_fd = open(src, O_RDONLY);
   if (in_fd < 0)
      return false;

   {
      struct stat dst_st;
      if (lstat(dst, &dst_st) == 0 && S_ISLNK(dst_st.st_mode))
         (void)unlink(dst);
   }

   {
      int flags = O_WRONLY | O_CREAT | O_TRUNC;
#ifdef O_NOFOLLOW
      flags |= O_NOFOLLOW;
#endif
      out_fd = open(dst, flags, mode & 0777);
   }
   if (out_fd < 0)
      goto done;
   created = true;

   for (;;)
   {
      ssize_t n = read(in_fd, buf, sizeof(buf));
      char *ptr;
      ssize_t left;

      if (n == 0)
         break;
      if (n < 0)
      {
         if (errno == EINTR)
            continue;
         goto done;
      }

      ptr  = buf;
      left = n;
      while (left > 0)
      {
         ssize_t written = write(out_fd, ptr, (size_t)left);
         if (written < 0)
         {
            if (errno == EINTR)
               continue;
            goto done;
         }
         if (written == 0)
            goto done;
         ptr  += written;
         left -= written;
      }
   }

   if (close(out_fd) != 0)
   {
      out_fd = -1;
      goto done;
   }
   out_fd = -1;
   (void)chmod(dst, mode & 0777);
   ok = true;

done:
   if (out_fd >= 0)
      close(out_fd);
   if (in_fd >= 0)
      close(in_fd);
   if (!ok && created)
      (void)unlink(dst);
   return ok;
}

static bool qnx_copy_directory_contents(const char *src, const char *dst)
{
   DIR *dir;
   struct dirent *entry;
   bool ok = true;

   dir = opendir(src);
   if (!dir)
      return false;

   {
      struct stat dst_st;
      if (lstat(dst, &dst_st) == 0)
      {
         if (!S_ISDIR(dst_st.st_mode))
         {
            (void)closedir(dir);
            return false;
         }
      }
      else if (errno == ENOENT)
      {
         if (mkdir(dst, 0777) != 0)
         {
            (void)closedir(dir);
            return false;
         }
      }
      else
      {
         (void)closedir(dir);
         return false;
      }
   }

   while ((entry = readdir(dir)) != NULL)
   {
      char src_child[PATH_MAX];
      char dst_child[PATH_MAX];
      struct stat st;

      if (!strcmp(entry->d_name, ".") || !strcmp(entry->d_name, ".."))
         continue;

      if (!qnx_path_join(src_child, sizeof(src_child), src, entry->d_name) ||
            !qnx_path_join(dst_child, sizeof(dst_child), dst, entry->d_name))
      {
         ok = false;
         continue;
      }

      if (lstat(src_child, &st) != 0)
      {
         ok = false;
         continue;
      }

      if (S_ISDIR(st.st_mode))
      {
         if (!qnx_copy_directory_contents(src_child, dst_child))
            ok = false;
      }
      else if (S_ISREG(st.st_mode))
      {
         if (!qnx_copy_file(src_child, dst_child, st.st_mode))
            ok = false;
      }
      else if (S_ISLNK(st.st_mode))
      {
         char target[PATH_MAX];
         ssize_t len = readlink(src_child, target, sizeof(target) - 1);
         if (len < 0 || (size_t)len >= sizeof(target) - 1)
         {
            ok = false;
            continue;
         }
         target[len] = '\0';
         (void)unlink(dst_child);
         if (symlink(target, dst_child) != 0)
            ok = false;
      }
   }

   (void)closedir(dir);
   return ok;
}

static void frontend_qnx_init(void *data)
{
   (void)data;
   verbosity_enable();
   bps_initialize();
}

static void frontend_qnx_shutdown(bool unused)
{
   (void)unused;
   gfx_ctx_qnx_platform_shutdown();
   bps_shutdown();
}

static int frontend_qnx_get_rating(void)
{
   /* TODO/FIXME - look at unique identifier per device and 
    * determine rating for some */
   return -1;
}

static void frontend_qnx_get_environment_settings(int *argc, char *argv[],
      void *data, void *params_data)
{
    char assets_path[PATH_MAX] = {0};
    char data_path[PATH_MAX] = {0};
    char user_path[PATH_MAX] = {0};
    char tmp_path[PATH_MAX] = {0};

    char workdir[PATH_MAX] = {0};

    if(getcwd(workdir, sizeof(workdir)) && !string_is_empty(workdir) &&
          qnx_path_join(assets_path, sizeof(assets_path),
             workdir, "app/native/assets") &&
          qnx_path_join(data_path, sizeof(data_path),
             workdir, "data") &&
          qnx_path_join(user_path, sizeof(user_path),
             workdir, "shared/misc/retroarch") &&
          qnx_path_join(tmp_path, sizeof(tmp_path),
             workdir, "tmp"))
    {
    }
    else
    {
       snprintf(assets_path, sizeof(assets_path), "app/native/assets");
       snprintf(data_path, sizeof(data_path), "data");
       snprintf(user_path, sizeof(user_path), "shared/misc/retroarch");
       snprintf(tmp_path, sizeof(tmp_path), "tmp");
    }

   // app data
   fill_pathname_join(g_defaults.dir.core, data_path,
         "cores", sizeof(g_defaults.dir.core));
   fill_pathname_join(g_defaults.dir.assets, data_path,
         "assets", sizeof(g_defaults.dir.assets));
   fill_pathname_join(g_defaults.dir.autoconfig, data_path,
         "autoconfig", sizeof(g_defaults.dir.autoconfig));
   fill_pathname_join(g_defaults.dir.cursor, data_path,
         "database/cursors", sizeof(g_defaults.dir.cursor));
   fill_pathname_join(g_defaults.dir.database, data_path,
         "database/rdb", sizeof(g_defaults.dir.database));
   fill_pathname_join(g_defaults.dir.core_info, data_path,
         "info", sizeof(g_defaults.dir.core_info));
   fill_pathname_join(g_defaults.dir.overlay, data_path,
         "overlays", sizeof(g_defaults.dir.overlay));
   fill_pathname_join(g_defaults.dir.shader, data_path,
         "shaders", sizeof(g_defaults.dir.shader));

   // user data
   fill_pathname_join(g_defaults.dir.cheats, user_path,
         "cheats", sizeof(g_defaults.dir.cheats));
   fill_pathname_join(g_defaults.dir.menu_config, user_path,
         "config", sizeof(g_defaults.dir.menu_config));
   fill_pathname_join(g_defaults.dir.menu_content, user_path,
         "content", sizeof(g_defaults.dir.menu_content));
   fill_pathname_join(g_defaults.dir.core_assets, user_path,
         "downloads", sizeof(g_defaults.dir.core_assets));
   fill_pathname_join(g_defaults.dir.audio_filter, user_path,
         "filters/audio", sizeof(g_defaults.dir.audio_filter));
   fill_pathname_join(g_defaults.dir.video_filter, user_path,
         "filters/video", sizeof(g_defaults.dir.video_filter));
   fill_pathname_join(g_defaults.dir.playlist, user_path,
         "playlists", sizeof(g_defaults.dir.playlist));
   fill_pathname_join(g_defaults.dir.remap, user_path,
         "remaps", sizeof(g_defaults.dir.remap));
   fill_pathname_join(g_defaults.dir.sram, user_path,
         "saves", sizeof(g_defaults.dir.sram));
   fill_pathname_join(g_defaults.dir.screenshot, user_path,
         "screenshots", sizeof(g_defaults.dir.screenshot));
   fill_pathname_join(g_defaults.dir.savestate, user_path,
         "states", sizeof(g_defaults.dir.savestate));
   fill_pathname_join(g_defaults.dir.system, user_path,
         "system", sizeof(g_defaults.dir.system));
   fill_pathname_join(g_defaults.dir.thumbnails, user_path,
         "thumbnails", sizeof(g_defaults.dir.thumbnails));
   fill_pathname_join(g_defaults.dir.wallpapers, user_path,
         "wallpapers", sizeof(g_defaults.dir.wallpapers));

   // tmp
   strlcpy(g_defaults.dir.cache, tmp_path, sizeof(g_defaults.dir.cache));

   // history and main config
   strlcpy(g_defaults.dir.content_history,
         user_path, sizeof(g_defaults.dir.content_history));
   fill_pathname_join(g_defaults.path.config, user_path,
         file_path_str(FILE_PATH_MAIN_CONFIG), sizeof(g_defaults.path.config));

   // bundle copy
   char data_assets_path[PATH_MAX] = {0};
   if (!qnx_path_join(data_assets_path, sizeof(data_assets_path),
            data_path, "assets"))
   {
      RARCH_LOG("Asset copy skipped: data assets path is too long.\n");
   }
   else if(!path_file_exists(data_assets_path))
   {
       RARCH_LOG( "Copying application assets to data directory...\n" );

       if(!qnx_copy_directory_contents(assets_path, data_path))
          RARCH_ERR( "Asset copy failed.\n" );
       else
          RARCH_LOG( "Asset copy successful.\n");
   }

   // create user data dirs
   path_mkdir(g_defaults.dir.cheats);
   path_mkdir(g_defaults.dir.menu_config);
   path_mkdir(g_defaults.dir.menu_content);
   path_mkdir(g_defaults.dir.core_assets);
   path_mkdir(g_defaults.dir.playlist);
   path_mkdir(g_defaults.dir.remap);
   path_mkdir(g_defaults.dir.savestate);
   path_mkdir(g_defaults.dir.screenshot);
   path_mkdir(g_defaults.dir.sram);
   path_mkdir(g_defaults.dir.system);
   path_mkdir(g_defaults.dir.thumbnails);

   // set glui as default menu
   snprintf(g_defaults.settings.menu, sizeof(g_defaults.settings.menu), "glui");
}

enum frontend_architecture frontend_qnx_get_architecture(void)
{
   return FRONTEND_ARCH_ARM;
}

frontend_ctx_driver_t frontend_ctx_qnx = {
   frontend_qnx_get_environment_settings,
   frontend_qnx_init,
   NULL,                         /* deinit */
   NULL,                         /* exitspawn */
   NULL,                         /* process_args */
   NULL,                         /* exec */
   NULL,                         /* set_fork */
   frontend_qnx_shutdown,
   NULL,                         /* get_name */
   NULL,                         /* get_os */
   frontend_qnx_get_rating,
   NULL,                         /* load_content */
   frontend_qnx_get_architecture,
   NULL,                         /* get_powerstate */
   NULL,                         /* parse_drive_list */
   NULL,                         /* get_mem_total */
   NULL,                         /* get_mem_free */
   NULL,                         /* install_signal_handler */
   NULL,                         /* get_sighandler_state */
   NULL,                         /* set_sighandler_state */
   NULL,                         /* destroy_sighandler_state */
   NULL,                         /* attach_console */
   NULL,                         /* detach_console */
   "qnx",
};
