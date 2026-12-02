/* -*- Mode: C; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*-
 *
 * Copyright (C) 2006 William Jon McCann <mccann@jhu.edu>
 * Copyright (C) 2018 Sean Davis <bluesabre@xfce.org>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 * Authors: William Jon McCann <mccann@jhu.edu>
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif /* HAVE_UNISTD_H */

#include <garcon/garcon.h>
#include <glib/gstdio.h>

#include "gs-debug.h"
#include "gs-theme-manager.h"

static void
gs_theme_manager_finalize (GObject *object);

struct _GSThemeInfo {
    char *name;
    char *exec;
    char *file_id;
    guint refcount;
};

struct GSThemeManagerPrivate {
    GarconMenu *menu;
};

G_DEFINE_TYPE_WITH_PRIVATE (GSThemeManager, gs_theme_manager, G_TYPE_OBJECT)

static gpointer theme_manager_object = NULL;

static const char *known_engine_locations[] = {
    SAVERDIR,
#ifdef XSCREENSAVER_HACK_DIR
    XSCREENSAVER_HACK_DIR,
#endif
    LIBEXECDIR "/xscreensaver",
    LIBDIR "/xscreensaver",
    "/usr/libexec/xscreensaver",
    "/usr/lib/xscreensaver",
    NULL
};

static void
update_xscreensaver_desktop_file_directory (void) {
    GHashTable *savers = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
    gchar *dirname = g_build_filename (g_get_user_data_dir (), "applications", "screensavers", NULL);
    if (!g_file_test (dirname, G_FILE_TEST_EXISTS)) {
        g_mkdir_with_parents (dirname, 0755);
    }

    /* add desktop files for existing screensaver binaries */
    for (gint i = 1; known_engine_locations[i] != NULL; i++) {
        GDir *dir = g_dir_open (known_engine_locations[i], 0, NULL);
        if (dir == NULL) {
            continue;
        }

        for (const gchar *name = g_dir_read_name (dir); name != NULL; name = g_dir_read_name (dir)) {
            gboolean is_saver = TRUE;
            for (gint j = 0; name[j] != '\0'; j++) {
                if (!g_ascii_isalnum (name[j]) || !g_ascii_islower (name[j])) {
                    is_saver = FALSE;
                    break;
                }
            }
            if (!is_saver) {
                continue;
            }

            gchar *basename = g_strdup_printf ("%s.desktop", name);
            gchar *filename = g_build_filename (dirname, basename, NULL);
            if (!g_file_test (filename, G_FILE_TEST_EXISTS)) {
                gchar *up_name = g_strdup (name);
                *up_name = g_ascii_toupper (*up_name);
                gchar *contents = g_strdup_printf (
                    "[Desktop Entry]\n"
                    "Name=%s\n"
                    "Exec=%s/%s --root\n"
                    "TryExec=%s/%s\n"
                    "StartupNotify=false\n"
                    "Terminal=false\n"
                    "Type=Application\n"
                    "Categories=Screensaver;\n"
                    "OnlyShowIn=XFCE;\n"
                    "Hidden=true\n",
                    up_name, known_engine_locations[i], name, known_engine_locations[i], name);

                g_file_set_contents (filename, contents, -1, NULL);
                g_free (contents);
                g_free (up_name);
            }

            g_hash_table_add (savers, basename);
            g_free (filename);
        }

        g_dir_close (dir);
    }

    /* remove desktop files that don't match a screensaver binary */
    GDir *dir = g_dir_open (dirname, 0, NULL);
    if (dir != NULL) {
        for (const gchar *name = g_dir_read_name (dir); name != NULL; name = g_dir_read_name (dir)) {
            if (!g_hash_table_contains (savers, name)) {
                gchar *filename = g_build_filename (dirname, name, NULL);
                g_unlink (filename);
                g_free (filename);
            }
        }
    }

    g_free (dirname);
    g_hash_table_destroy (savers);
}

/* Returns the full path to the queried command */
static char *
find_command (const char *command) {
    int i;

    if (g_path_is_absolute (command)) {
        char *dirname;

        dirname = g_path_get_dirname (command);
        for (i = 0; known_engine_locations[i]; i++) {
            if (strcmp (dirname, known_engine_locations[i]) == 0) {
                if (g_file_test (command, G_FILE_TEST_IS_EXECUTABLE)
                    && !g_file_test (command, G_FILE_TEST_IS_DIR)) {
                    g_free (dirname);
                    return g_strdup (command);
                }
            }
        }
        g_free (dirname);
    } else {
        for (i = 0; known_engine_locations[i]; i++) {
            char *path;

            path = g_build_filename (known_engine_locations[i], command, NULL);

            if (g_file_test (path, G_FILE_TEST_IS_EXECUTABLE)
                && !g_file_test (path, G_FILE_TEST_IS_DIR)) {
                return path;
            }

            g_free (path);
        }
    }

    return NULL;
}

static gboolean
check_command (const char *command) {
    char **argv;

    g_return_val_if_fail (command != NULL, FALSE);

    if (g_shell_parse_argv (command, NULL, &argv, NULL)) {
        char *path = find_command (argv[0]);
        g_strfreev (argv);

        if (path != NULL) {
            g_free (path);
            return TRUE;
        }
    }

    return FALSE;
}

static void
add_known_engine_locations_to_path (void) {
    static gboolean already_added;
    int i;
    GString *str;

    /* We only want to add the items to the path once */
    if (already_added) {
        return;
    }

    already_added = TRUE;

    /* TODO: set a default PATH ? */

    str = g_string_new (g_getenv ("PATH"));
    for (i = 0; known_engine_locations[i]; i++) {
        /* TODO: check that permissions are safe */
        if (g_file_test (known_engine_locations[i], G_FILE_TEST_IS_DIR)) {
            g_string_append_printf (str, ":%s", known_engine_locations[i]);
        }
    }

    g_setenv ("PATH", str->str, TRUE);
    g_string_free (str, TRUE);
}

void
gs_theme_info_unref (GSThemeInfo *info) {
    g_return_if_fail (info != NULL);
    g_return_if_fail (info->refcount > 0);

    if (--info->refcount == 0) {
        g_free (info->name);
        g_free (info->exec);
        g_free (info->file_id);

        g_free (info);
    }
}

const char *
gs_theme_info_get_id (GSThemeInfo *info) {
    g_return_val_if_fail (info != NULL, NULL);

    return info->file_id;
}

const char *
gs_theme_info_get_name (GSThemeInfo *info) {
    g_return_val_if_fail (info != NULL, NULL);

    return info->name;
}

const char *
gs_theme_info_get_exec (GSThemeInfo *info) {
    const char *exec;

    g_return_val_if_fail (info != NULL, NULL);

    if (check_command (info->exec)) {
        exec = info->exec;
    } else {
        exec = NULL;
    }

    return exec;
}

static GSThemeInfo *
gs_theme_info_new_from_garcon_menu_item (GarconMenuItem *item) {
    GSThemeInfo *info;
    const char *str;
    char *pos;

    info = g_new0 (GSThemeInfo, 1);

    info->refcount = 1;
    info->name = g_strdup (garcon_menu_item_get_name (item));
    info->exec = g_strdup (garcon_menu_item_get_command (item));

    /* remove the .desktop suffix */
    str = garcon_menu_item_get_desktop_id (item);
    pos = g_strrstr (str, ".desktop");
    if (pos) {
        info->file_id = g_strndup (str, pos - str);
    } else {
        info->file_id = g_strdup (str);
    }

    return info;
}

static GSThemeInfo *
find_info_for_id (GarconMenu *menu,
                  const char *id) {
    GSThemeInfo *info;
    GList *items;
    GList *l;

    items = garcon_menu_get_items (menu);

    info = NULL;

    for (l = items; l; l = l->next) {
        if (info == NULL) {
            GarconMenuItem *item = l->data;
            const char *file_id;

            file_id = garcon_menu_item_get_desktop_id (item);
            if (file_id && id && strcmp (file_id, id) == 0) {
                info = gs_theme_info_new_from_garcon_menu_item (item);
            }
        }
    }

    g_list_free (items);

    return info;
}

GSThemeInfo *
gs_theme_manager_lookup_theme_info (GSThemeManager *manager,
                                    const char *theme) {
    GSThemeInfo *info;
    char *id;

    g_return_val_if_fail (GS_IS_THEME_MANAGER (manager), NULL);
    g_return_val_if_fail (theme != NULL, NULL);

    id = g_strdup_printf ("%s.desktop", theme);
    info = find_info_for_id (manager->priv->menu, id);
    g_free (id);

    return info;
}

static void
theme_prepend_item (GSList **parent_list,
                    GarconMenuItem *item) {
    GSThemeInfo *info;

    info = gs_theme_info_new_from_garcon_menu_item (item);

    *parent_list = g_slist_prepend (*parent_list, info);
}

static void
make_theme_list (GSList **parent_list,
                 GarconMenu *menu) {
    GList *items;
    GList *l;

    items = garcon_menu_get_items (menu);

    for (l = items; l; l = l->next) {
        theme_prepend_item (parent_list, l->data);
    }

    g_list_free (items);

    *parent_list = g_slist_reverse (*parent_list);
}

GSList *
gs_theme_manager_get_info_list (GSThemeManager *manager) {
    GSList *l = NULL;

    g_return_val_if_fail (GS_IS_THEME_MANAGER (manager), NULL);

    make_theme_list (&l, manager->priv->menu);

    return l;
}

static void
gs_theme_manager_class_init (GSThemeManagerClass *klass) {
    GObjectClass *object_class = G_OBJECT_CLASS (klass);

    object_class->finalize = gs_theme_manager_finalize;
}

static GarconMenu *
get_themes_menu (void) {
    GarconMenu *menu = NULL;
    gchar *menu_file = g_strconcat (SYSCONFDIR, "/xdg/menus/xfce4-screensavers.menu", NULL);

    /* we only need to add the locations to the path once
       and since this is only run once we'll do it here */
    add_known_engine_locations_to_path ();

    update_xscreensaver_desktop_file_directory ();
    menu = garcon_menu_new_for_path (menu_file);
    if (!garcon_menu_load (menu, NULL, NULL)) {
        g_warning ("Failed to load menu.");
    }

    g_free (menu_file);
    return menu;
}

static void
gs_theme_manager_init (GSThemeManager *theme_manager) {
    theme_manager->priv = gs_theme_manager_get_instance_private (theme_manager);

    theme_manager->priv->menu = get_themes_menu ();
}

static void
gs_theme_manager_finalize (GObject *object) {
    GSThemeManager *theme_manager;

    g_return_if_fail (object != NULL);
    g_return_if_fail (GS_IS_THEME_MANAGER (object));

    theme_manager = GS_THEME_MANAGER (object);

    g_return_if_fail (theme_manager->priv != NULL);

    if (theme_manager->priv->menu != NULL) {
        g_object_unref (G_OBJECT (theme_manager->priv->menu));
    }

    G_OBJECT_CLASS (gs_theme_manager_parent_class)->finalize (object);
}

GSThemeManager *
gs_theme_manager_new (void) {
    if (theme_manager_object) {
        g_object_ref (theme_manager_object);
    } else {
        theme_manager_object = g_object_new (GS_TYPE_THEME_MANAGER, NULL);
        g_object_add_weak_pointer (theme_manager_object,
                                   (gpointer *) &theme_manager_object);
    }

    return GS_THEME_MANAGER (theme_manager_object);
}
