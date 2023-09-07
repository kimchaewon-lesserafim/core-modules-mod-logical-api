/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2023 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/
#include <stdarg.h>
#include <setjmp.h>
#include <stddef.h>
#include <cmocka.h>
#include <stdio.h>

#include <amxc/amxc.h>
#include <amxc/amxc_macros.h>
#include <amxp/amxp.h>
#include <amxd/amxd_object.h>
#include <amxb/amxb.h>
#include <amxd/amxd_transaction.h>
#include <amxut/amxut_bus.h>
#include <amxut/amxut_timer.h>

#include "../common_utils/common_utils.h"

#include "test_module.h"

#include "mod_force_doracycle.h"

static void set_status(amxd_object_t* obj, const char* status) {
    amxd_trans_t trans;
    amxd_trans_init(&trans);
    amxd_trans_select_object(&trans, obj);
    amxd_trans_set_value(cstring_t, &trans, "Status", status);
    assert_int_equal(amxd_trans_apply(&trans, amxut_bus_dm()), amxd_status_ok);
    amxd_trans_clean(&trans);
    handle_events();
}

void test_can_load_module(UNUSED void** state) {
    amxm_shared_object_t* so = NULL;
    assert_int_equal(amxm_so_open(&so, "target_module", "../modules_under_test/target_module.so"), 0);
    handle_events();
}

void test_toggle(UNUSED void** state) {
    int retval = 1;
    amxc_var_t data;
    amxc_var_t ret;
    amxd_object_t* eth_obj = amxd_dm_findf(amxut_bus_dm(), "Device.Ethernet.Link.dummy-ethernet.");
    amxd_object_t* wifi_obj = amxd_dm_findf(amxut_bus_dm(), "Device.WiFi.SSID.dummy-wifi.");

    amxc_var_init(&data);
    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    amxc_var_init(&ret);

    amxc_var_add_key(cstring_t, &data, "Interface", "Device.IP.Interface.lan.");

    assert_non_null(eth_obj);
    assert_non_null(wifi_obj);

    // Verify that we start with the interfaces enabled
    assert_true(amxd_object_get_value(bool, eth_obj, "Enable", NULL));
    assert_true(amxd_object_get_value(bool, wifi_obj, "Enable", NULL));

    // Toggle the interfaces
    retval = force_lowermost_layer_toggle(NULL, &data, &ret);
    assert_int_equal(retval, 0);
    handle_events();
    // After toggle both interface should go down
    assert_false(amxd_object_get_value(bool, eth_obj, "Enable", NULL));
    assert_false(amxd_object_get_value(bool, wifi_obj, "Enable", NULL));

    // Simulate Status going down on dummy-ethernet
    set_status(eth_obj, "Down");
    assert_true(amxd_object_get_value(bool, eth_obj, "Enable", NULL));
    assert_false(amxd_object_get_value(bool, wifi_obj, "Enable", NULL)); // Wifi interface should not be enabled after this

    // Simulate Status going down on dummy-wifi
    set_status(wifi_obj, "Down");
    assert_true(amxd_object_get_value(bool, eth_obj, "Enable", NULL));
    assert_true(amxd_object_get_value(bool, wifi_obj, "Enable", NULL));

    amxc_var_clean(&data);
    amxc_var_clean(&ret);
}
