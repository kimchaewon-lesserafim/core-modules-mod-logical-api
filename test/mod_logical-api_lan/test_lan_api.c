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

#include "test_lan_api.h"
#include "common_utils.h"
#include "logical_api.h"
#include "logical_api_mib.h"
#include "logical_api_utils.h"
#include "logical_api_lan.h"
#include "logical_api_component.h"

#define ODL_CONFIG "../common/odl/mock_config.odl"

int test_setup(void** state) {
    amxut_bus_setup(state);

    test_setup_parse_odl(ODL_CONFIG);

    assert_int_equal(_logical_api_main(AMXO_START, amxut_bus_dm(), amxut_bus_parser()), 0);

    amxut_bus_handle_events();
    return 0;
}

int test_teardown(UNUSED void** state) {
    amxm_close_all();
    cleanup_wan_priv_data(amxut_bus_dm());

    assert_int_equal(_logical_api_main(AMXO_STOP, amxut_bus_dm(), amxut_bus_parser()), 0);

    amxut_bus_teardown(state);
    return 0;
}

void test_private_ipv4_config(UNUSED void** state) {
    amxd_object_t* lan_obj = amxd_dm_findf(amxut_bus_dm(), "Logical.Interface.lan.%sLAN.", logical_get_prefix());
    amxd_object_t* config_obj = amxd_dm_findf(amxut_bus_dm(), "Logical.%sSubnet.Config.", logical_get_prefix());
    amxc_var_t ret;
    amxc_var_t parameters;
    amxc_var_t* ip_addr_var = NULL;

    assert_non_null(lan_obj);
    assert_non_null(config_obj);
    amxc_var_init(&ret);

    assert_int_equal(_GetIPv4Config(lan_obj, NULL, NULL, &ret), amxd_status_ok);
    assert_true(GET_BOOL(&ret, "Enable"));
    assert_string_equal("192.168.1.1", GET_CHAR(&ret, "IPAddress"));
    assert_string_equal("255.255.255.0", GET_CHAR(&ret, "SubnetMask"));
    assert_true(GETP_BOOL(&ret, "DHCPParameters.Enable"));
    assert_int_equal(43200, GETP_UINT32(&ret, "DHCPParameters.LeaseTime"));
    assert_string_equal("192.168.1.249", GETP_CHAR(&ret, "DHCPParameters.MaxAddress"));
    assert_string_equal("192.168.1.100", GETP_CHAR(&ret, "DHCPParameters.MinAddress"));
    assert_string_equal("lan", GETP_CHAR(&ret, "DHCPParameters.Pool"));

    amxc_var_clean(&ret);
    amxc_var_init(&ret);

    amxc_var_init(&parameters);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(bool, &parameters, "Enable", true);
    ip_addr_var = amxc_var_add_key(cstring_t, &parameters, "IPAddress", "192.168.2.1");
    amxc_var_add_key(cstring_t, &parameters, "SubnetMask", "255.255.255.0");
    // Fails because IPAddress conflicts with guest interface
    assert_int_equal(_SetIPv4Config(lan_obj, NULL, &parameters, NULL), amxd_status_invalid_function_argument);

    amxc_var_set(cstring_t, ip_addr_var, "192.169.12.11");
    amxc_var_add_key(bool, &parameters, "DHCPEnable", true);
    amxc_var_add_key(cstring_t, &parameters, "MinAddress", "192.168.8.100");
    amxc_var_add_key(cstring_t, &parameters, "MaxAddress", "192.168.8.249");
    amxc_var_add_key(cstring_t, &parameters, "Pool", "newpool");
    amxc_var_add_key(cstring_t, &parameters, "LeaseTime", "40000");
    // Fails because IPAddress is not in valid subnet set in mock_subnet.odl
    assert_int_equal(_SetIPv4Config(lan_obj, NULL, &parameters, NULL), amxd_status_invalid_function_argument);

    amxc_var_set(cstring_t, ip_addr_var, "192.168.8.1");
    // Succeeds because IPAddress is in valid subnet set in mock_subnet.odl
    assert_int_equal(_SetIPv4Config(lan_obj, NULL, &parameters, NULL), amxd_status_ok);

    amxd_object_set_value(cstring_t, config_obj, "InvalidSubnets", "192.168.8.0/24");
    amxd_object_set_value(cstring_t, config_obj, "ValidSubnets", "");
    // Fails because IPAddress is in invalid subnet
    assert_int_equal(_SetIPv4Config(lan_obj, NULL, &parameters, NULL), amxd_status_invalid_function_argument);

    amxc_var_set(cstring_t, ip_addr_var, "192.167.8.1");
    amxd_object_set_value(cstring_t, config_obj, "InvalidSubnets", "192.168.8.0/16");
    amxd_object_set_value(cstring_t, config_obj, "ValidSubnets", "");
    // Succeeds because IPAddress is not in invalid subnet
    assert_int_equal(_SetIPv4Config(lan_obj, NULL, &parameters, NULL), amxd_status_ok);

    amxc_var_set(cstring_t, ip_addr_var, "91.176.0.50");
    amxd_object_set_value(cstring_t, config_obj, "ValidSubnets", "91.176.140.205/15");
    // Succeeds because IPAddress is in valid subnet
    assert_int_equal(_SetIPv4Config(lan_obj, NULL, &parameters, NULL), amxd_status_ok);

    amxc_var_set(cstring_t, ip_addr_var, "91.177.250.253");
    // Succeeds because IPAddress is in valid subnet
    assert_int_equal(_SetIPv4Config(lan_obj, NULL, &parameters, NULL), amxd_status_ok);

    amxc_var_set(cstring_t, ip_addr_var, "192.168.8.12");
    amxd_object_set_value(cstring_t, config_obj, "ValidSubnets", "");
    amxd_object_set_value(cstring_t, config_obj, "InvalidSubnets", "");
    // Succeeds because there are no Valid or Invalid subnets defined
    assert_int_equal(_SetIPv4Config(lan_obj, NULL, &parameters, NULL), amxd_status_ok);

    assert_int_equal(_GetIPv4Config(lan_obj, NULL, NULL, &ret), amxd_status_ok);
    assert_int_equal(true, GET_BOOL(&ret, "Enable"));
    assert_string_equal("192.168.8.12", GET_CHAR(&ret, "IPAddress"));
    assert_string_equal("255.255.255.0", GET_CHAR(&ret, "SubnetMask"));
    assert_int_equal(true, GETP_BOOL(&ret, "DHCPParameters.Enable"));
    assert_int_equal(40000, GETP_UINT32(&ret, "DHCPParameters.LeaseTime"));
    assert_string_equal("192.168.8.249", GETP_CHAR(&ret, "DHCPParameters.MaxAddress"));
    assert_string_equal("192.168.8.100", GETP_CHAR(&ret, "DHCPParameters.MinAddress"));
    assert_string_equal("newpool", GETP_CHAR(&ret, "DHCPParameters.Pool"));
    assert_string_equal("192.168.8.12", GETP_CHAR(&ret, "DHCPParameters.DNSServers"));

    amxc_var_clean(&parameters);
    amxc_var_clean(&ret);
}

void test_alternative_ipv4_config(UNUSED void** state) {
    amxd_object_t* lan_obj = amxd_dm_findf(amxut_bus_dm(), "Logical.Interface.lan.%sLAN.", logical_get_prefix());
    amxc_var_t ret;
    amxc_var_t parameters;

    assert_non_null(lan_obj);
    amxc_var_init(&ret);

    amxc_var_init(&parameters);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(bool, &parameters, "Enable", true);
    amxc_var_add_key(cstring_t, &parameters, "IPAddress", "172.10.10.6");
    amxc_var_add_key(cstring_t, &parameters, "SubnetMask", "255.255.0.0");
    assert_int_equal(_SetAlternativeIPv4Config(lan_obj, NULL, &parameters, NULL), amxd_status_ok);

    assert_int_equal(_GetAlternativeIPv4Config(lan_obj, NULL, NULL, &ret), amxd_status_ok);
    assert_int_equal(true, GET_BOOL(&ret, "Enable"));
    assert_string_equal("172.10.10.6", GET_CHAR(&ret, "IPAddress"));
    assert_string_equal("255.255.0.0", GET_CHAR(&ret, "SubnetMask"));

    amxc_var_clean(&parameters);
    amxc_var_clean(&ret);
}

void test_ipv6_config(UNUSED void** state) {
    amxd_object_t* lan_obj = amxd_dm_findf(amxut_bus_dm(), "Logical.Interface.lan.%sLAN.", logical_get_prefix());
    amxc_var_t ret;
    amxc_var_t parameters;

    assert_non_null(lan_obj);
    amxc_var_init(&ret);

    assert_int_equal(_GetIPv6Config(lan_obj, NULL, NULL, &ret), amxd_status_ok);
    assert_true(GET_BOOL(&ret, "Enable"));
    assert_true(GETP_BOOL(&ret, "DHCPParameters.Enable"));
    assert_string_equal("lan", GETP_CHAR(&ret, "DHCPParameters.Pool"));
    assert_false(GETP_BOOL(&ret, "DHCPParameters.IANAEnable"));
    assert_false(GETP_BOOL(&ret, "DHCPParameters.IANAEnable"));
    assert_true(GETP_BOOL(&ret, "RAParameters.RAEnable"));
    assert_string_equal("lan", GETP_CHAR(&ret, "RAParameters.RAPool"));

    amxc_var_init(&parameters);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(bool, &parameters, "Enable", true);
    amxc_var_add_key(bool, &parameters, "DHCPv6Enable", true);
    amxc_var_add_key(bool, &parameters, "IANAEnable", true);
    amxc_var_add_key(bool, &parameters, "IAPDEnable", false);
    amxc_var_add_key(cstring_t, &parameters, "DHCPv6Pool", "newpool");
    amxc_var_add_key(bool, &parameters, "RAEnable", true);
    amxc_var_add_key(cstring_t, &parameters, "RAPool", "newpool");
    assert_int_equal(_SetIPv6Config(lan_obj, NULL, &parameters, NULL), amxd_status_ok);

    amxc_var_clean(&ret);
    amxc_var_init(&ret);

    assert_int_equal(_GetIPv6Config(lan_obj, NULL, NULL, &ret), amxd_status_ok);
    assert_true(GET_BOOL(&ret, "Enable"));
    assert_true(GETP_BOOL(&ret, "DHCPParameters.Enable"));
    assert_true(GETP_BOOL(&ret, "DHCPParameters.IANAEnable"));
    assert_false(GETP_BOOL(&ret, "DHCPParameters.IAPDEnable"));
    assert_string_equal("newpool", GETP_CHAR(&ret, "DHCPParameters.Pool"));
    assert_true(GETP_BOOL(&ret, "RAParameters.RAEnable"));
    assert_string_equal("newpool", GETP_CHAR(&ret, "RAParameters.RAPool"));

    amxc_var_clean(&parameters);
    amxc_var_clean(&ret);
}

void test_lower_layer_config(UNUSED void** state) {
    amxc_var_t parameters;
    amxd_object_t* lan_obj = amxd_dm_findf(amxut_bus_dm(), "Logical.Interface.lan.%sLAN.", logical_get_prefix());
    amxd_object_t* guest_obj = amxd_dm_findf(amxut_bus_dm(), "Logical.Interface.guest.%sLAN.", logical_get_prefix());

    amxc_var_init(&parameters);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &parameters, "LowerLayerInterface", "Device.Ethernet.Interface.2.");

    // Fails because Device.Ethernet.Interface.2 is part of lan interface hierarchy
    assert_int_equal(_AddLowerLayerInterface(guest_obj, NULL, &parameters, NULL), amxd_status_invalid_function_argument);
    assert_int_equal(_RemoveLowerLayerInterface(guest_obj, NULL, &parameters, NULL), amxd_status_invalid_function_argument);

    assert_int_equal(_RemoveLowerLayerInterface(lan_obj, NULL, &parameters, NULL), amxd_status_ok);
    assert_int_equal(_AddLowerLayerInterface(guest_obj, NULL, &parameters, NULL), amxd_status_ok);

    amxc_var_clean(&parameters);
    amxc_var_init(&parameters);

    amxc_var_add_key(cstring_t, &parameters, "LowerLayerInterface", "Device.Ethernet.Interface.nonexisting.");
    // Fails because Device.Ethernet.Interface.nonexisting doesn't exist
    assert_int_equal(_AddLowerLayerInterface(guest_obj, NULL, &parameters, NULL), amxd_status_object_not_found);
    assert_int_equal(_RemoveLowerLayerInterface(guest_obj, NULL, &parameters, NULL), amxd_status_object_not_found);

    amxc_var_clean(&parameters);
}

void test_domain_search_list(UNUSED void** state) {
    amxc_var_t parameters;
    amxc_string_t lan_obj_string;
    amxd_object_t* lan_obj = NULL;
    amxc_var_t* tmp = NULL;
    amxc_var_t option_params;
    char* ra_pool = NULL;

    amxc_var_init(&option_params);

    amxc_var_init(&parameters);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);

    amxc_string_init(&lan_obj_string, 0);
    amxc_string_setf(&lan_obj_string, "Logical.Interface.lan.%sLAN.", logical_get_prefix());

    lan_obj = amxd_dm_findf(amxut_bus_dm(), amxc_string_get(&lan_obj_string, 0));
    assert_non_null(lan_obj);

    amxc_var_add_key(cstring_t, &parameters, "path", amxc_string_get(&lan_obj_string, 0));
    tmp = amxc_var_add_new_key(&parameters, "parameters");
    amxc_var_set_type(tmp, AMXC_VAR_ID_HTABLE);
    tmp = amxc_var_add_new_key(tmp, "DomainSearchList");
    amxc_var_set_type(tmp, AMXC_VAR_ID_HTABLE);
    tmp = amxc_var_add_key(cstring_t, tmp, "to", "be.softathome.com,rd.softathome.com,softathome.com");

    _domain_search_list_changed(NULL, &parameters, NULL);

    component_get_parameters(&option_params, "DHCPv4Server.Pool.*.Option.[Tag == '119'].", dhcpv4_get_context());
    assert_true(GET_BOOL(&option_params, "Enable"));
    assert_string_equal(GET_CHAR(&option_params, "Value"),
                        "0262650A736F66746174686F6D6503636F6D000272640A736F66746174686F6D6503636F6D000A736F66746174686F6D6503636F6D00");

    component_get_parameters(&option_params, "DHCPv6Server.Pool.*.Option.[Tag == '24'].", dhcpv6_get_context());
    assert_true(GET_BOOL(&option_params, "Enable"));
    assert_string_equal(GET_CHAR(&option_params, "Value"),
                        "0262650A736F66746174686F6D6503636F6D000272640A736F66746174686F6D6503636F6D000A736F66746174686F6D6503636F6D00");

    ra_pool = component_get_path_instance(device_get_context(), "Device.RouterAdvertisement.InterfaceSetting.[DNSSL == 'be.softathome.com,rd.softathome.com,softathome.com']");
    assert_non_null(ra_pool);

    amxc_var_set(cstring_t, tmp, "");
    _domain_search_list_changed(NULL, &parameters, NULL);

    component_get_parameters(&option_params, "DHCPv4Server.Pool.*.Option.[Tag == '119'].", dhcpv4_get_context());
    assert_false(GET_BOOL(&option_params, "Enable"));
    assert_string_equal(GET_CHAR(&option_params, "Value"), "");

    component_get_parameters(&option_params, "DHCPv6Server.Pool.*.Option.[Tag == '24'].", dhcpv6_get_context());
    assert_false(GET_BOOL(&option_params, "Enable"));
    assert_string_equal(GET_CHAR(&option_params, "Value"), "");

    component_get_param(&option_params, ra_pool, ra_get_context(), "DNSSL");
    assert_string_equal(GETP_CHAR(&option_params, "0.0.DNSSL"), "");

    amxc_var_clean(&parameters);
    amxc_var_clean(&option_params);
    amxc_string_clean(&lan_obj_string);
    free(ra_pool);
}
