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
