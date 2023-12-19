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
#include <amxut/amxut_bus.h>

#include "test_wan_api.h"
#include "common_utils.h"

int test_setup(void** state) {
    unittests_setup_t ctx;
    ctx.include_dns = true;
    mod_logical_unittests_setup(state, &ctx);
    return 0;
}

int test_teardown(void** state) {
    mod_logical_unittests_teardown(state);
    return 0;
}

void test_getwanstatus_ppp(UNUSED void** state) {
    amxd_object_t* wan_obj = amxd_dm_findf(amxut_bus_dm(), "%s", "Logical.Interface.wan_ppp.WAN");
    amxc_var_t ret;
    amxc_var_t parameters;
    amxc_var_t* dnsserv_ppp = NULL;
    amxc_var_t* dnsserv_ppp_csv = NULL;

    assert_non_null(wan_obj);

    // PPP
    amxc_var_init(&ret);
    amxc_var_init(&parameters);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);
    assert_int_equal(amxd_object_invoke_function(wan_obj, "GetWANStatus", &parameters, &ret), 0);

    assert_string_equal(GET_CHAR(&ret, "LinkState"), "Up");
    assert_string_equal(GET_CHAR(&ret, "LinkType"), "Ethernet");
    assert_string_equal(GET_CHAR(&ret, "Protocol"), "PPP");
    assert_string_equal(GET_CHAR(&ret, "IPv6Protocol"), "DHCP");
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
    assert_string_equal(GET_CHAR(dnsserv_ppp_csv, NULL), "0.0.0.1,0.0.0.2");
    amxc_var_clean(&ret);
    amxc_var_clean(&parameters);
}

void test_getwanstatus_dhcp(UNUSED void** state) {
    amxd_object_t* wan_obj = amxd_dm_findf(amxut_bus_dm(), "%s", "Logical.Interface.wan_dhcp.WAN");
    amxc_var_t ret;
    amxc_var_t parameters;
    amxc_var_t* dnsserv_dhcp = NULL;
    amxc_var_t* dnsserv_dhcp4_csv = NULL;
    amxc_var_t* dnsserv_dhcp6_csv = NULL;

    assert_non_null(wan_obj);

    amxc_var_init(&ret);
    amxc_var_init(&parameters);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);
    component_set_str_param("Device.IP.Interface.2.IPv4Address.1.", amxb_be_who_has("Device."), "AddressingType", "DHCP");
    assert_int_equal(amxd_object_invoke_function(wan_obj, "GetWANStatus", &parameters, &ret), 0);

    assert_string_equal(GET_CHAR(&ret, "LinkState"), "Up");
    assert_string_equal(GET_CHAR(&ret, "LinkType"), "Ethernet");
    assert_string_equal(GET_CHAR(&ret, "Protocol"), "DHCP");
    assert_string_equal(GET_CHAR(&ret, "IPv6Protocol"), "PPP");
    assert_string_equal(GET_CHAR(&ret, "MACAddress"), "AA:AA:AA:AA:AA:AA");
    assert_string_equal(GET_CHAR(&ret, "DHCPv4Status"), "Bound");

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
    assert_string_equal(GET_CHAR(dnsserv_dhcp4_csv, NULL), "0.0.0.3,0.0.0.4");

    // DNS v6
    dnsserv_dhcp6_csv = GET_ARG(dnsserv_dhcp, "v6");
    assert_non_null(dnsserv_dhcp6_csv);
    assert_string_equal(amxc_var_type_name_of(dnsserv_dhcp6_csv), AMXC_VAR_NAME_CSV_STRING);
    assert_string_equal(GET_CHAR(dnsserv_dhcp6_csv, NULL), "fe80:beff:beff::,fe80:beaf:beaf::");

    amxc_var_clean(&ret);
    amxc_var_clean(&parameters);
}

void test_getwanstatus_static(UNUSED void** state) {
    amxd_object_t* wan_obj = amxd_dm_findf(amxut_bus_dm(), "%s", "Logical.Interface.wan_static.WAN");
    amxc_var_t ret;
    amxc_var_t parameters;
    amxc_var_t* dnsserv_static = NULL;
    amxc_var_t* dnsserv_static_csv = NULL;

    assert_non_null(wan_obj);

    amxc_var_init(&ret);
    amxc_var_init(&parameters);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);
    component_set_str_param("Device.IP.Interface.2.IPv4Address.1.", amxb_be_who_has("Device."), "AddressingType", "Static");
    assert_int_equal(amxd_object_invoke_function(wan_obj, "GetWANStatus", &parameters, &ret), 0);

    assert_string_equal(GET_CHAR(&ret, "LinkState"), "Up");
    assert_string_equal(GET_CHAR(&ret, "LinkType"), "Ethernet");
    assert_string_equal(GET_CHAR(&ret, "Protocol"), "Static");
    assert_string_equal(GET_CHAR(&ret, "MACAddress"), "AA:AA:AA:AA:AA:AA");
    assert_string_equal(GET_CHAR(&ret, "IPAddress"), "235.235.235.235");
    assert_string_equal(GET_CHAR(&ret, "RemoteGateway"), "192.168.17.89");

    dnsserv_static = GET_ARG(&ret, "DNSServers");
    assert_non_null(dnsserv_static);

    // DNS v4
    dnsserv_static_csv = GET_ARG(dnsserv_static, "v4");
    assert_non_null(dnsserv_static_csv);
    assert_string_equal(amxc_var_type_name_of(dnsserv_static_csv), AMXC_VAR_NAME_CSV_STRING);
    assert_string_equal(GET_CHAR(dnsserv_static_csv, NULL), "0.0.0.7");

    amxc_var_clean(&ret);
    amxc_var_clean(&parameters);
}
