/*
   src/filemanager - tests for the order of the "External panelize" list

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

#include "src/filemanager/panelize.c"

/* --------------------------------------------------------------------------------------------- */

static void
teardown (void)
{
    external_panelize_free ();
}

/* --------------------------------------------------------------------------------------------- */

START_TEST (test_panelize_order)
{
    // given
    const char *const labels[] = { "d", "a", "f", "c", "b", "e" };
    const char *const expected[] = { "a", "b", "c", "d", "e", "f" };

    // when
    for (size_t i = 0; i < G_N_ELEMENTS (labels); i++)
        add2panelize (g_strdup (labels[i]), g_strdup ("ls"));

    // then
    ck_assert_uint_eq (g_slist_length (panelize), G_N_ELEMENTS (expected));

    for (size_t i = 0; i < G_N_ELEMENTS (expected); i++)
    {
        const panelize_entry_t *entry = (const panelize_entry_t *) g_slist_nth_data (panelize, i);

        mctest_assert_str_eq (entry->label, expected[i]);
    }
}
END_TEST

/* --------------------------------------------------------------------------------------------- */

int
main (void)
{
    TCase *tc_core;

    tc_core = tcase_create ("Core");

    tcase_add_checked_fixture (tc_core, NULL, teardown);

    // Add new tests here: ***************
    tcase_add_test (tc_core, test_panelize_order);
    // ***********************************

    return mctest_run_all (tc_core);
}

/* --------------------------------------------------------------------------------------------- */
