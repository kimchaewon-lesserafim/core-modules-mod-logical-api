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
#include <string.h>

#include <amxc/amxc_macros.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "logical_api_wan.h"
#include "logical_api.h"
#include "logical_api_utils.h"
#include "logical_api_getters.h"

#define ME "wan-api"

static void wan_info_ctor(amxd_object_t* object) {
    wan_info_t* wan_info = NULL;

    if(object->priv != NULL) {
        SAH_TRACEZ_ERROR(ME, "Trying to allocate an already initialized wan_info_t structure");
        goto exit;
    }

    wan_info = calloc(1, sizeof(wan_info_t));
    when_null_trace(wan_info, exit, ERROR, "Failed to allocate memory for WAN object private data");

    object->priv = wan_info;
exit:
    return;
}

static void nm_addr_cb(const amxc_var_t* result, void* userdata, bool ipv6) {
    amxc_var_t* addr_var = NULL;
    amxd_object_t* wan_obj = NULL;
    amxd_trans_t* trans = NULL;
    const char* addr_param = ipv6 ? "IPv6Address" : "IPv4Address";

    when_null_trace(userdata, exit, ERROR, "Address callback userdata is NULL");
    wan_obj = (amxd_object_t*) userdata;

    addr_var = GETI_ARG(result, 0);
    trans = trans_create(wan_obj);

    if(addr_var == NULL) {
        amxd_trans_set_value(cstring_t, trans, addr_param, "");
    } else {
        amxd_trans_set_param(trans, addr_param, GET_ARG(addr_var, "Address"));
    }

    trans_apply(trans);
exit:
    return;
}

static void ipv4_addr_cb(UNUSED const char* sig_name, const amxc_var_t* result, void* userdata) {
    return nm_addr_cb(result, userdata, false);
}

static void ipv6_addr_cb(UNUSED const char* sig_name, const amxc_var_t* result, void* userdata) {
    return nm_addr_cb(result, userdata, true);
}

static int nm_open_addr_queries(amxd_object_t* object) {
    int rv = -1;
    wan_info_t* wan_info = NULL;
    char* logical_if = NULL;

    when_null_trace(object, exit, ERROR, "Hostname object is NULL");
    wan_info = (wan_info_t*) object->priv;
    when_null_trace(wan_info, exit, ERROR, "Private hostname data is NULL");

    logical_if = amxd_object_get_path(amxd_object_findf(object, "^"), AMXD_OBJECT_INDEXED | AMXD_OBJECT_TERMINATE);
    when_str_empty_trace(logical_if, exit, ERROR, "Couldn't find logical interface");

    if(wan_info->ipv4_addr_query != NULL) {
        netmodel_closeQuery(wan_info->ipv4_addr_query);
    }
    if(wan_info->ipv6_addr_query != NULL) {
        netmodel_closeQuery(wan_info->ipv6_addr_query);
    }

    wan_info->ipv4_addr_query = netmodel_openQuery_getAddrs(logical_if,
                                                            "logical-api", "ipv4 && global", "down", ipv4_addr_cb, object);
    wan_info->ipv6_addr_query = netmodel_openQuery_getAddrs(logical_if,
                                                            "logical-api", "ipv6 && global", "down", ipv6_addr_cb, object);
    when_null_trace(wan_info->ipv4_addr_query, exit, ERROR, "Failed to open IPv4 address query on '%s'", logical_if);
    when_null_trace(wan_info->ipv6_addr_query, exit, ERROR, "Failed to open IPv6 address query on '%s'", logical_if);
    rv = 0;

exit:
    free(logical_if);
    return rv;
}

void register_wan_functions(void) {
    amxp_slot_connect(&(logical_get_dm()->sigmngr), "dm:mib-added", "mib == 'wan_mib'", _wan_mib_added, NULL);
}

void _wan_mib_added(UNUSED const char* const sig_name,
                    const amxc_var_t* const data,
                    UNUSED void* const priv
                    ) {
    amxd_object_t* obj = amxd_dm_signal_get_object(logical_get_dm(), data);
    amxd_object_t* wan_obj = NULL;

    wan_obj = amxd_object_findf(obj, "%sWAN.", logical_get_prefix());
    when_null_trace(wan_obj, exit, ERROR, "WAN object is NULL");

    wan_info_ctor(wan_obj);
    when_failed_trace(nm_open_addr_queries(wan_obj), exit, ERROR, "Failed to open query for hostname");

exit:
    return;
}

static void WANStatus_fill_link_and_mac_info(amxc_var_t* wan_status, amxc_var_t* intf_info) {
    const char* logical_intf = GET_CHAR(intf_info, "LogicalIntf");
    char* eth_intf = get_eth_link_intf(logical_intf);
    const char* gpon_intf = get_gpon_intf(logical_intf, intf_info);
    const char* link_type = NULL;

    // LinkType
    if((eth_intf == NULL) && (gpon_intf != NULL)) {
        amxc_var_add_key(cstring_t, wan_status, "LinkType", "Gpon");
    } else if((gpon_intf == NULL) && (eth_intf != NULL)) {
        amxc_var_add_key(cstring_t, wan_status, "LinkType", "Ethernet");
    } else {
        amxc_var_add_key(cstring_t, wan_status, "LinkType", "Unknown");
    }

    link_type = GET_CHAR(wan_status, "LinkType");

    // LinkState
    if(strcmp(link_type, "Gpon") == 0) {
        amxc_var_add_key(cstring_t, wan_status, "LinkState", get_status(gpon_intf, true) ? "Up" : "Down");
    } else if(strcmp(link_type, "Ethernet") == 0) {
        amxc_var_add_key(cstring_t, wan_status, "LinkState", get_status(eth_intf, false) ? "Up" : "Down");
    } else {
        amxc_var_add_key(cstring_t, wan_status, "LinkState", "Down");
    }

    // MACAddress
    if(strcmp(link_type, "Gpon") == 0) {
        get_device_macaddr(gpon_intf, wan_status);
    } else if(strcmp(link_type, "Ethernet") == 0) {
        get_device_macaddr(eth_intf, wan_status);
    }

    free(eth_intf);
    return;
}

static void WANStatus_fill_protocol_info(amxc_var_t* wan_status, amxc_var_t* intf_info) {
    const char* logical_intf = GET_CHAR(intf_info, "LogicalIntf");
    const char* ppp_intf = get_ppp_intf(logical_intf, intf_info);
    const char* dhcpv4_intf = get_dhcp_intf(logical_intf, intf_info, true);
    const char* dhcpv6_intf = get_dhcp_intf(logical_intf, intf_info, false);

    if(ppp_intf != NULL) {
        amxc_var_add_key(cstring_t, wan_status, "Protocol", "PPP");
    } else if((dhcpv4_intf != NULL) || (dhcpv6_intf != NULL)) {
        amxc_var_add_key(cstring_t, wan_status, "Protocol", "DHCP");
    } else {
        amxc_var_add_key(cstring_t, wan_status, "Protocol", "Unknown");
    }

    return;
}

static void WANStatus_fill_connection_info(amxc_var_t* wan_status, amxc_var_t* intf_info) {
    const char* prot_type = GET_CHAR(wan_status, "Protocol");
    const char* ppp_intf = GET_CHAR(intf_info, "PPPIntf");
    const char* dhcpv4_intf = GET_CHAR(intf_info, "DHCPv4Intf");
    const char* dhcpv6_intf = GET_CHAR(intf_info, "DHCPv6Intf");

    // ConnectionState
    if(strcmp(prot_type, "PPP") == 0) {
        char* connection_state = get_connection_status(ppp_intf, true, false);
        amxc_var_add_key(cstring_t, wan_status, "ConnectionState", (const char*) connection_state);
        free(connection_state);
    } else if(strcmp(prot_type, "DHCP") == 0) {
        char* connection_state_v4 = get_connection_status(dhcpv4_intf, false, true);
        amxc_var_add_key(cstring_t, wan_status, "DHCPv4Status", (const char*) connection_state_v4);
        char* connection_state_v6 = get_connection_status(dhcpv6_intf, false, false);
        amxc_var_add_key(cstring_t, wan_status, "DHCPv6Status", (const char*) connection_state_v6);
        free(connection_state_v4);
        free(connection_state_v6);
    }

    // LastConnectionError
    if(strcmp(prot_type, "PPP") == 0) {
        char* connection_error = get_last_conn_error(ppp_intf);
        amxc_var_add_key(cstring_t, wan_status, "LastConnectionError", (const char*) connection_error);
        free(connection_error);
    }

    return;
}

static void WANStatus_fill_address_info(amxc_var_t* wan_status, amxc_var_t* intf_info) {
    const char* prot_type = GET_CHAR(wan_status, "Protocol");

    if(prot_type && (strcmp(prot_type, "UnknownProtocol") != 0)) {
        const char* log_intf = GET_CHAR(intf_info, "LogicalIntf");
        amxc_var_t* addrs_params = NULL;
        when_null(log_intf, exit);
        addrs_params = get_addrs(log_intf);
        when_null(addrs_params, exit);
        amxc_var_for_each(ip_block, addrs_params) {
            const char* family = GET_CHAR(ip_block, "Family");

            if(family != NULL) {
                if(strncmp(family, "ipv4", 4) == 0) {
                    char* remote_gw_dhcp = NULL;
                    // IPAddress
                    amxc_var_add_key(cstring_t, wan_status, "IPAddress", GET_CHAR(ip_block, "Address"));
                    // RemoteGateway
                    if(strcmp(prot_type, "PPP") == 0) {
                        amxc_var_add_key(cstring_t, wan_status, "RemoteGateway", GET_CHAR(ip_block, "Peer"));
                    } else {
                        remote_gw_dhcp = get_ipv4_router(log_intf);
                        amxc_var_add_key(cstring_t, wan_status, "RemoteGateway", (const char*) remote_gw_dhcp);
                    }
                    free(remote_gw_dhcp);
                }
                if(strncmp(family, "ipv6", 4) == 0) {
                    const char* ipv6_type = GET_CHAR(ip_block, "TypeFlags");
                    if((ipv6_type != NULL) && (strncmp(ipv6_type, "@gua", 4) == 0)) {
                        // IPv6Address
                        amxc_var_add_key(cstring_t, wan_status, "IPv6Address", GET_CHAR(ip_block, "Address"));
                    }
                }
            }
        }
        amxc_var_delete(&addrs_params);
    }

exit:
    return;
}

static void WANStatus_fill_ipv6prefix_info(amxc_var_t* wan_status, amxc_var_t* intf_info) {
    const char* prot_type = GET_CHAR(wan_status, "Protocol");
    const char* log_intf = GET_CHAR(intf_info, "LogicalIntf");
    char* ipv6prefix_param = NULL;

    // Addrs
    if(log_intf && prot_type && (strcmp(prot_type, "UnknownProtocol") != 0)) {
        ipv6prefix_param = get_ipv6prefix(log_intf);
        // IPv6DelegatedPrefix
        amxc_var_add_key(cstring_t, wan_status, "IPv6DelegatedPrefix", (const char*) ipv6prefix_param);
    }

    free(ipv6prefix_param);
    return;
}

static void WANStatus_fill_dnsserver_info(amxc_var_t* wan_status, amxc_var_t* intf_info) {
    const char* prot_type = GET_CHAR(wan_status, "Protocol");

    if(prot_type && (strcmp(prot_type, "UnknownProtocol") != 0)) {
        char* dnsserv_v4 = NULL;
        char* dnsserv_v6 = NULL;
        amxc_var_t* dnsserver_lists = amxc_var_add_key(amxc_htable_t, wan_status, "DNSServers", NULL);
        if(strcmp(prot_type, "DHCP") == 0) {
            const char* dhcpv4_intf = GET_CHAR(intf_info, "DHCPv4Intf");
            const char* dhcpv6_intf = GET_CHAR(intf_info, "DHCPv6Intf");
            when_null(dhcpv4_intf, exit);
            get_dnsservers(dhcpv4_intf, &dnsserv_v4, false, true);
            when_null(dhcpv6_intf, exit);
            get_dnsservers(dhcpv6_intf, &dnsserv_v6, false, false);
        } else {
            const char* ppp_intf = GET_CHAR(intf_info, "PPPIntf");
            when_null(ppp_intf, exit);
            // The tr181 only exposes IPv4 addresses
            // See https://usp-data-models.broadband-forum.org/tr-181-2-12-0-usp.html#D.Device:2.Device.PPP.Interface.IPv6CP.
            get_dnsservers(ppp_intf, &dnsserv_v4, true, true);
        }

        amxc_var_add_key(csv_string_t, dnsserver_lists, "v4", (const char*) dnsserv_v4);
        amxc_var_add_key(csv_string_t, dnsserver_lists, "v6", (const char*) dnsserv_v6);
        free(dnsserv_v4);
        free(dnsserv_v6);
    }

exit:
    return;
}

amxd_status_t _GetWANStatus(amxd_object_t* object,
                            UNUSED amxd_function_t* func,
                            UNUSED amxc_var_t* args,
                            amxc_var_t* ret) {

    amxd_status_t rv = amxd_status_unknown_error;
    char* logical_intf = NULL;
    amxc_var_t intf_info;

    amxc_var_init(&intf_info);
    amxc_var_set_type(&intf_info, AMXC_VAR_ID_HTABLE);
    amxc_var_set_type(ret, AMXC_VAR_ID_HTABLE);

    logical_intf = amxd_object_get_path(amxd_object_get_parent(object), AMXD_OBJECT_INDEXED | AMXD_OBJECT_TERMINATE);
    amxc_var_add_key(cstring_t, &intf_info, "LogicalIntf", logical_intf);
    when_null_trace(GET_CHAR(&intf_info, "LogicalIntf"), exit, ERROR, "Could not find Logical interface");

    WANStatus_fill_link_and_mac_info(ret, &intf_info);
    WANStatus_fill_protocol_info(ret, &intf_info);
    WANStatus_fill_connection_info(ret, &intf_info);
    WANStatus_fill_address_info(ret, &intf_info);
    WANStatus_fill_ipv6prefix_info(ret, &intf_info);
    WANStatus_fill_dnsserver_info(ret, &intf_info);

    rv = amxd_status_ok;
exit:
    amxc_var_clean(&intf_info);
    free(logical_intf);
    return rv;
}
