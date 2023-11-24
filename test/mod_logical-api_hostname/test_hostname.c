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
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>
#include <amxc/amxc_macros.h>
#include <amxm/amxm.h>
#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_object_event.h>
#include <amxd/amxd_transaction.h>
#include <amxo/amxo.h>
#include <amxut/amxut_bus.h>

#include "test_hostname.h"
#include "common_utils.h"
#include "logical_api.h"
#include "logical_api_mib.h"
#include "logical_api_utils.h"
#include "logical_api_hostname.h"
#include "mock_amxb.h"

#define ODL_CONFIG "../common/odl/mock_config.odl"


int test_setup(void** state) {
    amxut_bus_setup(state);

    amxo_resolver_ftab_add(amxut_bus_parser(), "hostname_added", AMXO_FUNC(_hostname_added));
    amxo_resolver_ftab_add(amxut_bus_parser(), "hostname_removed", AMXO_FUNC(_hostname_removed));
    amxo_resolver_ftab_add(amxut_bus_parser(), "toggle_hostname", AMXO_FUNC(_toggle_hostname));
    amxo_resolver_ftab_add(amxut_bus_parser(), "ip_version_changed", AMXO_FUNC(_ip_version_changed));
    amxo_resolver_ftab_add(amxut_bus_parser(), "name_changed", AMXO_FUNC(_name_changed));

    set_exp_function("RemoveHost");
    test_setup_parse_odl(ODL_CONFIG);

    assert_int_equal(_logical_api_main(AMXO_START, amxut_bus_dm(), amxut_bus_parser()), 0);

    amxut_bus_handle_events();
    return 0;
}

int test_teardown(void** state) {
    amxm_close_all();
    cleanup_wan_priv_data(amxut_bus_dm());

    assert_int_equal(_logical_api_main(AMXO_STOP, amxut_bus_dm(), amxut_bus_parser()), 0);

    amxut_bus_teardown(state);
    return 0;
}

void test_hostname(UNUSED void** state) {
    amxd_object_t* hostname_multi_inst_obj = amxd_dm_findf(amxut_bus_dm(), "Logical.Interface.lan.%sLAN.HostName", logical_get_prefix());
    amxd_object_t* hostname_obj = NULL;
    amxc_var_t values;
    amxd_trans_t* trans = NULL;
    amxc_var_t* exp_args = NULL;

    amxd_trans_new(&trans);
    amxc_var_init(&values);
    amxc_var_set_type(&values, AMXC_VAR_ID_HTABLE);
    amxc_var_new(&exp_args);
    amxc_var_set_type(exp_args, AMXC_VAR_ID_HTABLE);

    assert_non_null(hostname_multi_inst_obj);
    amxc_var_add_key(cstring_t, exp_args, "Alias", "myhost");
    amxc_var_add_key(bool, exp_args, "Enable", true);
    amxc_var_add_key(bool, exp_args, "Exclusive", true);
    amxc_var_add_key(cstring_t, exp_args, "IPAddresses", "");
    amxc_var_add_key(cstring_t, exp_args, "Interface", "Device.Logical.Interface.2.");
    amxc_var_add_key(cstring_t, exp_args, "Name", "prplOS");
    set_expected_args(exp_args);

    set_exp_function("SetHost");
    amxd_trans_select_object(trans, hostname_multi_inst_obj);
    amxd_trans_add_inst(trans, 0, "myhost");
    assert_int_equal(amxd_trans_apply(trans, amxut_bus_dm()), 0);
    amxut_bus_handle_events();

    hostname_obj = amxd_dm_findf(amxut_bus_dm(), "Logical.Interface.lan.%sLAN.HostName.myhost.", logical_get_prefix());
    assert_non_null(hostname_obj);

    amxc_var_clean(exp_args);
    amxc_var_set_type(exp_args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, exp_args, "Alias", "myhost");
    amxc_var_add_key(bool, exp_args, "Enable", false);
    set_expected_args(exp_args);

    amxd_trans_clean(trans);
    amxd_trans_select_object(trans, hostname_obj);
    amxd_trans_set_value(bool, trans, "Enable", false);
    assert_int_equal(amxd_trans_apply(trans, amxut_bus_dm()), 0);
    amxut_bus_handle_events();

    amxd_trans_clean(trans);
    amxd_trans_select_object(trans, hostname_obj);
    amxd_trans_set_value(cstring_t, trans, "Name", "newhostname");
    amxd_trans_set_value(uint32_t, trans, "IPVersion", 4);
    assert_int_equal(amxd_trans_apply(trans, amxut_bus_dm()), 0);
    amxut_bus_handle_events();

    amxc_var_clean(exp_args);
    amxc_var_set_type(exp_args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, exp_args, "Alias", "myhost");
    amxc_var_add_key(bool, exp_args, "Enable", true);
    amxc_var_add_key(bool, exp_args, "Exclusive", true);
    amxc_var_add_key(cstring_t, exp_args, "IPAddresses", "");
    amxc_var_add_key(cstring_t, exp_args, "Interface", "Device.Logical.Interface.2.");
    amxc_var_add_key(cstring_t, exp_args, "Name", "newhostname");
    set_expected_args(exp_args);

    amxd_trans_clean(trans);
    amxd_trans_select_object(trans, hostname_obj);
    amxd_trans_set_value(bool, trans, "Enable", true);
    assert_int_equal(amxd_trans_apply(trans, amxut_bus_dm()), 0);
    amxut_bus_handle_events();

    amxd_trans_clean(trans);
    set_exp_function("RemoveHost");
    amxd_trans_select_object(trans, hostname_multi_inst_obj);
    amxd_trans_del_inst(trans, 1, "myhost");
    assert_int_equal(amxd_trans_apply(trans, amxut_bus_dm()), 0);
    amxut_bus_handle_events();

    delete_expected_args();
    amxc_var_clean(&values);
    amxc_var_delete(&exp_args);
    amxd_trans_delete(&trans);
}