/*
   src/filemanager - tests for search_content()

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

#include "src/vfs/local/local.h"

/* Redirect the calls in find.c to the mocks. */
#define mc_refresh        mc_refresh__mock
#define tty_get_event     tty_get_event__mock
#define dlg_process_event dlg_process_event__mock
#include "src/filemanager/find.c"

/* --------------------------------------------------------------------------------------------- */

#define TEST_FILE "find__search_content.txt"

static WDialog *dlg;
static int tty_get_event__calls;

/* --------------------------------------------------------------------------------------------- */

/* @Mock */
void
mc_refresh (void)
{
}

/* --------------------------------------------------------------------------------------------- */

/* @Mock */
int
tty_get_event (struct Gpm_Event *event, gboolean redo_event, gboolean block)
{
    (void) event;
    (void) redo_event;
    (void) block;

    tty_get_event__calls++;

    return ' ';
}

/* --------------------------------------------------------------------------------------------- */

/* @Mock */
void
dlg_process_event (WDialog *h, int key, Gpm_Event *event)
{
    (void) key;
    (void) event;

    // like the "Suspend" button
    WIDGET (h)->state &= ~WST_IDLE;
}

/* --------------------------------------------------------------------------------------------- */

static void
setup (void)
{
    GString *text;
    int i;

    str_init_strings (NULL);
    vfs_init ();
    vfs_init_localfs ();
    vfs_setup_work_dir ();

    text = g_string_new ("");
    for (i = 1; i <= 600; i++)
        g_string_append (text, i == 10 || i == 250 || i == 590 ? "needle\n" : "some other text\n");
    g_file_set_contents (TEST_FILE, text->str, text->len, NULL);
    g_string_free (text, TRUE);

    dlg = g_new0 (WDialog, 1);
    WIDGET (dlg)->rect.cols = 80;
    dlg->ret_value = B_USER;
    find_list = listbox_new (0, 0, 10, 80, FALSE, NULL);
    status_label = label_new (0, 0, NULL);
    found_num_label = label_new (0, 0, NULL);
    search_content_handle = mc_search_new ("needle", NULL);
}

/* --------------------------------------------------------------------------------------------- */

static void
teardown (void)
{
    mc_search_free (search_content_handle);
    widget_destroy (WIDGET (found_num_label));
    widget_destroy (WIDGET (status_label));
    widget_destroy (WIDGET (find_list));
    g_free (dlg);
    MC_PTR_FREE (old_dir);

    unlink (TEST_FILE);

    vfs_shut ();
    str_uninit_strings ();
}

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_continue_suspended_search)
{
    static const char *const expected[] = { ".", "    10:" TEST_FILE, "    250:" TEST_FILE,
                                            "    590:" TEST_FILE };
    gboolean suspended = TRUE;
    int i;

    // suspend after every 256 lines
    for (i = 0; i < 3 && suspended; i++)
    {
        WIDGET (dlg)->state |= WST_IDLE;
        suspended = search_content (dlg, ".", TEST_FILE);
    }

    ck_assert (!suspended);
    ck_assert_int_eq (tty_get_event__calls, 2);
    ck_assert_int_eq (listbox_get_length (find_list), G_N_ELEMENTS (expected));
    for (i = 0; i < (int) G_N_ELEMENTS (expected); i++)
        mctest_assert_str_eq (listbox_get_nth_entry (find_list, i)->text, expected[i]);
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

int
main (void)
{
    TCase *tc_core;

    tc_core = tcase_create ("Core");

    tcase_add_checked_fixture (tc_core, setup, teardown);

    tcase_add_test (tc_core, test_continue_suspended_search);

    return mctest_run_all (tc_core);
}

/* --------------------------------------------------------------------------------------------- */
