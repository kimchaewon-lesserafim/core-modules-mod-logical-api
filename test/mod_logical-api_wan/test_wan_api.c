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
#include <amxd/amxd_transaction.h>
#include <amxo/amxo.h>

#include "test_wan_api.h"
#include "dummy_backend.h"
#include "common_utils.h"
#include "logical_api.h"
#include "logical_api_mib.h"
#include "logical_api_utils.h"
#include "logical_api_wan.h"
#include "logical_api_component.h"

#define ODL_CONFIG "../common/odl/mock_config.odl"

static amxd_dm_t dm;
static amxo_parser_t parser;
static amxb_bus_ctx_t* bus_ctx = NULL;

static void handle_events(void) {
    while(amxp_signal_read() == 0) {
    }
}

int test_setup(UNUSED void** state) {
    amxd_object_t* root_obj = NULL;

    assert_int_equal(amxd_dm_init(&dm), amxd_status_ok);
    assert_int_equal(amxo_parser_init(&parser), 0);

    test_register_dummy_be();

    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    // Create dummy/fake bus connections
    assert_int_equal(amxb_connect(&bus_ctx, "dummy:/tmp/dummy.sock"), 0);
    amxo_connection_add(&parser, amxb_get_fd(bus_ctx), connection_read, "dummy:/tmp/dummy.sock", AMXO_BUS, bus_ctx);
    // Register data model
    amxb_register(bus_ctx, &dm);
    assert_int_equal(amxo_parser_parse_file(&parser, ODL_CONFIG, root_obj), 0);

    assert_int_equal(_logical_api_main(AMXO_START, &dm, &parser), 0);

    handle_events();

    return 0;
}

int test_teardown(UNUSED void** state) {
    amxm_close_all();
    cleanup_wan_priv_data(&dm);

    assert_int_equal(_logical_api_main(AMXO_STOP, &dm, &parser), 0);
    assert_int_equal(test_unregister_dummy_be(), 0);
    amxo_parser_clean(&parser);
    amxd_dm_clean(&dm);
    return 0;
}

void test_getwanstatus(UNUSED void** state) {
    amxd_object_t* wan_obj = amxd_dm_findf(logical_get_dm(), "Logical.Interface.wan.%sWAN", logical_get_prefix());
    amxc_var_t ret;
    amxc_var_t* dnsserv_ppp = NULL;
    amxc_var_t* dnsserv_ppp_csv = NULL;
    amxc_string_t dnsserv_ppp_csv_str;
    amxc_var_t dnsserv_ppp_list_str;

    amxc_var_t* dnsserv_dhcp = NULL;
    amxc_var_t* dnsserv_dhcp4_csv = NULL;
    amxc_var_t* dnsserv_dhcp6_csv = NULL;
    amxc_string_t dnsserv_dhcp_csv_str;
    amxc_var_t dnsserv_dhcp_list_str;

    assert_non_null(wan_obj);
    amxc_var_init(&ret);

    // PPP
    _GetWANStatus(wan_obj, NULL, NULL, &ret);

    assert_string_equal(GET_CHAR(&ret, "LinkState"), "Up");
    assert_string_equal(GET_CHAR(&ret, "LinkType"), "Ethernet");
    assert_string_equal(GET_CHAR(&ret, "Protocol"), "PPP");
    assert_string_equal(GET_CHAR(&ret, "MACAddress"), "AA:AA:AA:AA:AA:AA");
    assert_string_equal(GET_CHAR(&ret, "ConnectionState"), "Connected");
    assert_string_equal(GET_CHAR(&ret, "LastConnectionError"), "ERROR_NONE");

    assert_string_equal(GET_CHAR(&ret, "IPAddress"), "235.235.235.235");
    assert_string_equal(GET_CHAR(&ret, "RemoteGateway"), "8.8.8.8");
    assert_string_equal(GET_CHAR(&ret, "IPv6Address"), "2804::2804::8");
    assert_string_equal(GET_CHAR(&ret, "IPv6DelegatedPrefix"), "2000:bee:bee:bee::/48");

    dnsserv_ppp = GET_ARG(&ret, "DNSServers");
    assert_non_null(dnsserv_ppp);

    dnsserv_ppp_csv = GET_ARG(dnsserv_ppp, "v4");
    assert_non_null(dnsserv_ppp_csv);
    assert_string_equal(amxc_var_type_name_of(dnsserv_ppp_csv), AMXC_VAR_NAME_CSV_STRING);

    amxc_string_init(&dnsserv_ppp_csv_str, 0);

    amxc_string_set(&dnsserv_ppp_csv_str, amxc_var_constcast(cstring_t, dnsserv_ppp_csv));

    amxc_var_init(&dnsserv_ppp_list_str);
    assert_int_equal(amxc_string_csv_to_var(&dnsserv_ppp_csv_str, &dnsserv_ppp_list_str, NULL), 0);

    assert_string_equal(GETI_CHAR(&dnsserv_ppp_list_str, 0), "0.0.0.1");
    assert_string_equal(GETI_CHAR(&dnsserv_ppp_list_str, 1), "0.0.0.2");

    amxc_string_clean(&dnsserv_ppp_csv_str);
    amxc_var_clean(&dnsserv_ppp_list_str);
    amxc_var_clean(&ret);

    // DHCP
    amxc_var_init(&ret);
    component_set_str_param("Device.IP.Interface.2.IPv4Address.1.", device_get_context(), "AddressingType", "DHCP");
    _GetWANStatus(wan_obj, NULL, NULL, &ret);

    assert_string_equal(GET_CHAR(&ret, "LinkState"), "Up");
    assert_string_equal(GET_CHAR(&ret, "LinkType"), "Ethernet");
    assert_string_equal(GET_CHAR(&ret, "Protocol"), "DHCP");
    assert_string_equal(GET_CHAR(&ret, "MACAddress"), "AA:AA:AA:AA:AA:AA");
    assert_string_equal(GET_CHAR(&ret, "DHCPv4Status"), "Bound");
    assert_string_equal(GET_CHAR(&ret, "DHCPv6Status"), "Bound");

    assert_string_equal(GET_CHAR(&ret, "IPAddress"), "235.235.235.235");
    assert_string_equal(GET_CHAR(&ret, "RemoteGateway"), "7.7.7.7");
    assert_string_equal(GET_CHAR(&ret, "IPv6Address"), "2804::2804::8");
    assert_string_equal(GET_CHAR(&ret, "IPv6DelegatedPrefix"), "2000:bee:bee:bee::/48");

    dnsserv_dhcp = GET_ARG(&ret, "DNSServers");
    assert_non_null(dnsserv_dhcp);

    // DNS v4
    dnsserv_dhcp4_csv = GET_ARG(dnsserv_dhcp, "v4");
    assert_non_null(dnsserv_dhcp4_csv);
    assert_string_equal(amxc_var_type_name_of(dnsserv_dhcp4_csv), AMXC_VAR_NAME_CSV_STRING);

    amxc_string_init(&dnsserv_dhcp_csv_str, 0);
    amxc_string_set(&dnsserv_dhcp_csv_str, amxc_var_constcast(cstring_t, dnsserv_dhcp4_csv));

    amxc_var_init(&dnsserv_dhcp_list_str);
    assert_int_equal(amxc_string_csv_to_var(&dnsserv_dhcp_csv_str, &dnsserv_dhcp_list_str, NULL), 0);

    assert_string_equal(GETI_CHAR(&dnsserv_dhcp_list_str, 0), "0.0.0.3");
    assert_string_equal(GETI_CHAR(&dnsserv_dhcp_list_str, 1), "0.0.0.4");

    amxc_string_clean(&dnsserv_dhcp_csv_str);
    amxc_var_clean(&dnsserv_dhcp_list_str);

    // DNS v6
    dnsserv_dhcp6_csv = GET_ARG(dnsserv_dhcp, "v6");
    assert_non_null(dnsserv_dhcp6_csv);
    assert_string_equal(amxc_var_type_name_of(dnsserv_dhcp6_csv), AMXC_VAR_NAME_CSV_STRING);

    amxc_string_init(&dnsserv_dhcp_csv_str, 0);
    amxc_string_set(&dnsserv_dhcp_csv_str, amxc_var_constcast(cstring_t, dnsserv_dhcp6_csv));

    amxc_var_init(&dnsserv_dhcp_list_str);
    assert_int_equal(amxc_string_csv_to_var(&dnsserv_dhcp_csv_str, &dnsserv_dhcp_list_str, NULL), 0);

    assert_string_equal(GETI_CHAR(&dnsserv_dhcp_list_str, 0), "fe80:beat:beat::");
    assert_string_equal(GETI_CHAR(&dnsserv_dhcp_list_str, 1), "fe80:beff:beff::");

    amxc_string_clean(&dnsserv_dhcp_csv_str);
    amxc_var_clean(&dnsserv_dhcp_list_str);

    amxc_var_clean(&ret);
}
