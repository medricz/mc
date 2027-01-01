/*
   src/filemanager - tests for add2hotlist_cmd()

   Copyright (C) 2026
   Free Software Foundation, Inc.

   This file is part of the Midnight Commander.

   The Midnight Commander is free software: you can redistribute it
   and/or modify it under the terms of the GNU General Public License as
   published by the Free Software Foundation, either version 3 of the License,
   or (at your option) any later version.

   The Midnight Commander is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#define TEST_SUITE_NAME "/src/filemanager"

#include "tests/mctest.h"

#include <signal.h>
#include <sys/resource.h>
#include <utime.h>

#include <glib/gstdio.h>

#include "src/vfs/local/local.h"

#include "src/filemanager/hotlist.c"

/* --------------------------------------------------------------------------------------------- */

static char *config_dir;
static char *hotlist_path;
static gboolean error_shown;

/* --------------------------------------------------------------------------------------------- */

/* @Mock */
void
message (int flags, const char *title, const char *text, ...)
{
    (void) title;
    (void) text;
    error_shown = (flags == D_ERROR);
}

/* --------------------------------------------------------------------------------------------- */

/* @Mock */
char *
input_dialog (const char *header, const char *text, const char *history_name, const char *def_text,
              input_complete_t completion_flags)
{
    (void) header;
    (void) text;
    (void) history_name;
    (void) def_text;
    (void) completion_flags;

    return g_strdup ("new");
}

/* --------------------------------------------------------------------------------------------- */

static void
setup (void)
{
    config_dir = g_dir_make_tmp ("mc-hotlist-XXXXXX", NULL);
    ck_assert_ptr_nonnull (config_dir);
    g_unsetenv ("MC_PROFILE_ROOT");
    g_setenv ("XDG_CONFIG_HOME", config_dir, TRUE);
    g_setenv ("XDG_CACHE_HOME", config_dir, TRUE);
    g_setenv ("XDG_DATA_HOME", config_dir, TRUE);

    str_init_strings ("UTF-8");
    vfs_init ();
    vfs_init_localfs ();
    vfs_setup_work_dir ();

    mc_config_init_config_paths (NULL);
    hotlist_path = mc_config_get_full_path (MC_HOTLIST_FILE);
}

/* --------------------------------------------------------------------------------------------- */

static void
teardown (void)
{
    char *backup_path;
    char *mc_dir;

    done_hotlist ();
    mc_config_deinit_config_paths ();

    vfs_shut ();
    str_uninit_strings ();

    backup_path = g_strconcat (hotlist_path, ".bak", (char *) NULL);
    g_unlink (backup_path);
    g_free (backup_path);
    g_unlink (hotlist_path);
    mc_dir = g_path_get_dirname (hotlist_path);
    g_rmdir (mc_dir);
    g_free (mc_dir);
    g_rmdir (config_dir);

    g_free (hotlist_path);
    g_free (config_dir);
}

/* --------------------------------------------------------------------------------------------- */

static void
write_hotlist (const char *content, const time_t mtime)
{
    const struct utimbuf t = { mtime, mtime };

    ck_assert (g_file_set_contents (hotlist_path, content, -1, NULL));
    ck_assert_int_eq (utime (hotlist_path, &t), 0);
}

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_keep_entries_of_other_instance)
{
    // given
    WPanel panel;
    char *content = NULL;

    memset (&panel, 0, sizeof (panel));
    panel.cwd_vpath = vfs_path_from_str ("/dir");

    write_hotlist ("GROUP \"work\"\nENDGROUP\nGROUP \"work\"\nENDGROUP\n", 1000);
    load_hotlist ();
    current_group = hotlist->head->next;

    // another instance adds an entry
    write_hotlist ("GROUP \"work\"\nENDGROUP\nGROUP \"work\"\nENDGROUP\n"
                   "ENTRY \"other\" URL \"/other\"\n",
                   2000);

    // when
    add2hotlist_cmd (&panel);

    // then: keep the other entry and add to the second group
    ck_assert (g_file_get_contents (hotlist_path, &content, NULL, NULL));
    mctest_assert_str_eq (content,
                          "GROUP \"work\"\nENDGROUP\n"
                          "GROUP \"work\"\n  ENTRY \"new\" URL \"/dir\"\nENDGROUP\n"
                          "ENTRY \"other\" URL \"/other\"\n");

    g_free (content);
    vfs_path_free (panel.cwd_vpath, TRUE);
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_repair_hotlist)
{
    WPanel panel;
    char *content = NULL;
    const char *broken = "ENTRY \"old\" XX \"/old\"\n";

    memset (&panel, 0, sizeof (panel));
    panel.cwd_vpath = vfs_path_from_str ("/dir");
    write_hotlist ("ENTRY \"old\" URL \"/old\"\n", 1000);
    load_hotlist ();

    write_hotlist (broken, 2000);
    error_shown = FALSE;
    add2hotlist_cmd (&panel);
    ck_assert (error_shown);
    ck_assert (g_file_get_contents (hotlist_path, &content, NULL, NULL));
    mctest_assert_str_eq (content, broken);
    g_free (content);

    // Repair the file in the same second and try again.
    write_hotlist ("ENTRY \"old\" URL \"/old\"\n", 2000);
    add2hotlist_cmd (&panel);
    ck_assert (g_file_get_contents (hotlist_path, &content, NULL, NULL));
    mctest_assert_str_eq (content, "ENTRY \"old\" URL \"/old\"\nENTRY \"new\" URL \"/dir\"\n");
    g_free (content);
    vfs_path_free (panel.cwd_vpath, TRUE);
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_add_from_open_dialog)
{
    // given
    WPanel panel;
    struct hotlist *entry = NULL;

    memset (&panel, 0, sizeof (panel));
    panel.cwd_vpath = vfs_path_from_str ("/dir");

    write_hotlist ("ENTRY \"old\" URL \"/old\"\n", 1000);
    load_hotlist ();

    l_hotlist = listbox_new (0, 0, 10, 20, FALSE, NULL);
    fill_listbox (l_hotlist);
    hotlist_state.running = TRUE;

    // another instance adds an entry
    write_hotlist ("ENTRY \"old\" URL \"/old\"\nENTRY \"other\" URL \"/other\"\n", 2000);

    // when
    add2hotlist_cmd (&panel);

    // then: the shown list is still valid and has the new entry
    ck_assert_ptr_nonnull (l_hotlist);
    ck_assert_int_eq (listbox_get_length (l_hotlist), 2);
    listbox_set_current (l_hotlist, 0);
    listbox_get_current (l_hotlist, NULL, (void **) &entry);
    mctest_assert_str_eq (entry->directory, "/old");
    listbox_set_current (l_hotlist, 1);
    listbox_get_current (l_hotlist, NULL, (void **) &entry);
    mctest_assert_str_eq (entry->directory, "/dir");

    hotlist_state.running = FALSE;
    listbox_remove_list (l_hotlist);
    widget_destroy (WIDGET (l_hotlist));
    vfs_path_free (panel.cwd_vpath, TRUE);
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

/* @DataSource("test_keep_entry_if_save_failed_ds") */
static const struct test_keep_entry_if_save_failed_ds
{
    rlim_t max_file_size;
} test_keep_entry_if_save_failed_ds[] = {
    { 30 },  // enough for the backup, but only for a part of the new file
    { 10 },  // not enough for the backup
};

/* @Test(dataSource = "test_keep_entry_if_save_failed_ds") */
START_PARAMETRIZED_TEST (test_keep_entry_if_save_failed, test_keep_entry_if_save_failed_ds)
{
    // given
    WPanel panel;
    struct rlimit old_limit, limit;
    char *content = NULL;

    memset (&panel, 0, sizeof (panel));
    panel.cwd_vpath = vfs_path_from_str ("/dir");

    write_hotlist ("ENTRY \"old\" URL \"/old\"\n", 1000);
    load_hotlist ();

    // when
    signal (SIGXFSZ, SIG_IGN);
    ck_assert_int_eq (getrlimit (RLIMIT_FSIZE, &old_limit), 0);
    limit = old_limit;
    limit.rlim_cur = data->max_file_size;
    ck_assert_int_eq (setrlimit (RLIMIT_FSIZE, &limit), 0);
    add2hotlist_cmd (&panel);
    ck_assert_int_eq (setrlimit (RLIMIT_FSIZE, &old_limit), 0);

    // then: the old file is still there
    ck_assert (g_file_get_contents (hotlist_path, &content, NULL, NULL));
    mctest_assert_str_eq (content, "ENTRY \"old\" URL \"/old\"\n");
    g_free (content);

    // when: the file is newer and another entry is added
    write_hotlist ("ENTRY \"old\" URL \"/old\"\n", time (NULL) + 10);
    add2hotlist_cmd (&panel);

    // then: both new entries are saved
    ck_assert (g_file_get_contents (hotlist_path, &content, NULL, NULL));
    mctest_assert_str_eq (content,
                          "ENTRY \"old\" URL \"/old\"\n"
                          "ENTRY \"new\" URL \"/dir\"\n"
                          "ENTRY \"new\" URL \"/dir\"\n");

    g_free (content);
    vfs_path_free (panel.cwd_vpath, TRUE);
}
END_PARAMETRIZED_TEST

/* --------------------------------------------------------------------------------------------- */

int
main (void)
{
    TCase *tc_core;

    tc_core = tcase_create ("Core");

    tcase_add_checked_fixture (tc_core, setup, teardown);

    // Add new tests here: ***************
    tcase_add_test (tc_core, test_keep_entries_of_other_instance);
    tcase_add_test (tc_core, test_repair_hotlist);
    tcase_add_test (tc_core, test_add_from_open_dialog);
    mctest_add_parameterized_test (tc_core, test_keep_entry_if_save_failed,
                                   test_keep_entry_if_save_failed_ds);
    // ***********************************

    return mctest_run_all (tc_core);
}

/* --------------------------------------------------------------------------------------------- */
