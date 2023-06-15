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

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <amxc/amxc_macros.h>

#include "logical_api_hostname.h"
#include "logical_api.h"
#include "logical_api_utils.h"

#define ME "hostname"

// Forward declaration
void hostname_priv_t_ctor(amxd_object_t* hostname_obj);
void cleanup_priv_data(amxd_object_t* hostname_obj);

static int dns_call_function(const char* method, amxc_var_t* args, amxc_var_t* ret) {
    return amxb_call(dns_get_context(), "DNS.", method, args, ret, 3);
}

static int dns_remove_hostname(const char* alias) {
    int rv = -1;
    amxc_var_t ret;
    amxc_var_t params;

    amxc_var_init(&ret);
    amxc_var_init(&params);
    amxc_var_set_type(&params, AMXC_VAR_ID_HTABLE);

    when_str_empty_trace(alias, exit, ERROR, "Failed to remove hostname, alias is empty");
    amxc_var_add_key(cstring_t, &params, "Alias", alias);

    rv = dns_call_function("RemoveHost", &params, &ret);
    when_failed_trace(rv, exit, ERROR, "Failed to remove hostname with alias %s", alias);

    rv = 0;
exit:
    amxc_var_clean(&ret);
    amxc_var_clean(&params);
    return rv;
}

static int dns_set_hostname(amxc_var_t* parameters) {
    amxc_var_t ret;
    int rv = -1;

    amxc_var_init(&ret);
    when_null_trace(parameters, exit, ERROR, "Parameters variant is NULL");

    rv = dns_call_function("SetHost", parameters, &ret);
    when_failed_trace(rv, exit, ERROR, "Failed to call DNS function SetHost");
    when_str_empty_trace(GETI_CHAR(&ret, 0), exit, ERROR, "Failed to set hostname");
    rv = 0;

exit:
    amxc_var_clean(&ret);
    return rv;
}

static int dns_disable_hostname(const char* alias) {
    amxc_var_t params;
    int rv = -1;

    amxc_var_init(&params);
    amxc_var_set_type(&params, AMXC_VAR_ID_HTABLE);

    when_str_empty_trace(alias, exit, ERROR, "Failed to remove hostname, alias is empty");

    amxc_var_add_key(cstring_t, &params, "Alias", alias);
    amxc_var_add_key(bool, &params, "Enable", false);
    rv = dns_set_hostname(&params);
exit:
    amxc_var_clean(&params);
    return rv;
}

static void nm_addr_cb(UNUSED const char* sig_name, const amxc_var_t* result, void* userdata) {
    amxc_var_t addr_list;
    amxc_string_t addr_str;
    amxc_var_t params;
    amxd_object_t* hostname_obj = NULL;
    amxc_var_t* ip_version = NULL;
    char* logical_if = NULL;
    amxc_string_t logical_intf_str;

    amxc_string_init(&logical_intf_str, 0);
    amxc_var_init(&addr_list);
    amxc_var_set_type(&addr_list, AMXC_VAR_ID_LIST);
    amxc_string_init(&addr_str, 0);
    amxc_var_init(&params);

    when_null_trace(userdata, exit, ERROR, "Address callback userdata is NULL");
    hostname_obj = (amxd_object_t*) userdata;

    amxc_var_for_each(var, result) {
        amxc_var_add(cstring_t, &addr_list, GET_CHAR(var, "Address"));
    }
    amxc_string_join_var(&addr_str, &addr_list, ",");

    logical_if = amxd_object_get_path(amxd_object_findf(hostname_obj, "^.^.^"), AMXD_OBJECT_INDEXED | AMXD_OBJECT_TERMINATE);
    when_str_empty_trace(logical_if, exit, ERROR, "Couldn't find logical interface");

    amxc_string_set(&logical_intf_str, logical_if);
    if(amxc_string_search(&logical_intf_str, "Device.", 0) == -1) {
        amxc_string_prepend(&logical_intf_str, "Device.", 7);
    }

    amxd_object_get_params(userdata, &params, amxd_dm_access_protected);
    ip_version = amxc_var_take_key(&params, "IPVersion");
    amxc_var_delete(&ip_version);

    amxc_var_add_key(bool, &params, "Exclusive", true);
    amxc_var_add_key(cstring_t, &params, "Interface", amxc_string_get(&logical_intf_str, 0));
    amxc_var_add_key(cstring_t, &params, "IPAddresses", amxc_string_get(&addr_str, 0));

    when_failed_trace(dns_set_hostname(&params), exit, ERROR, "Failed to set hostname");

exit:
    amxc_string_clean(&logical_intf_str);
    amxc_string_clean(&addr_str);
    amxc_var_clean(&addr_list);
    amxc_var_clean(&params);
    free(logical_if);
    return;
}

static int nm_open_addr_query(amxd_object_t* hostname_obj) {
    int rv = -1;
    hostname_priv_t* hostname_priv = NULL;
    char* logical_if = NULL;
    uint32_t ip_version = 0;
    amxc_string_t flag_str;

    amxc_string_init(&flag_str, 0);

    when_null_trace(hostname_obj, exit, ERROR, "Hostname object is NULL");
    hostname_priv = (hostname_priv_t*) hostname_obj->priv;
    when_null_trace(hostname_priv, exit, ERROR, "Private hostname data is NULL");

    logical_if = amxd_object_get_path(amxd_object_findf(hostname_obj, "^.^.^"), AMXD_OBJECT_INDEXED | AMXD_OBJECT_TERMINATE);
    when_str_empty_trace(logical_if, exit, ERROR, "Couldn't find logical interface");

    ip_version = amxd_object_get_value(uint32_t, hostname_obj, "IPVersion", NULL);
    if(ip_version == 0) {
        amxc_string_setf(&flag_str, "%s", "@private || @gua");
    } else if(ip_version == 6) {
        amxc_string_setf(&flag_str, "%s", "@gua");
    } else {
        amxc_string_setf(&flag_str, "%s", "@private");
    }

    netmodel_closeQuery(hostname_priv->nm_addr_query);
    hostname_priv->nm_addr_query = netmodel_openQuery_getAddrs(logical_if, "lan-mgr", amxc_string_get(&flag_str, 0), "down", nm_addr_cb, hostname_obj);
    when_null_trace(hostname_priv->nm_addr_query, exit, ERROR, "Failed to open address query on '%s'", logical_if);
    rv = 0;

exit:
    amxc_string_clean(&flag_str);
    free(logical_if);
    return rv;
}

void _hostname_added(UNUSED const char* const sig_name,
                     const amxc_var_t* const data,
                     UNUSED void* const priv
                     ) {
    amxd_object_t* obj = amxd_dm_signal_get_object(logical_get_dm(), data);
    amxd_object_t* hostname_obj = NULL;
    bool enable = GETP_BOOL(data, "parameters.Enable");

    when_null_trace(obj, exit, ERROR, "Data model object from signal %s is NULL", sig_name);
    hostname_obj = amxd_object_get_instance(obj, NULL, GET_UINT32(data, "index"));
    when_null_trace(hostname_obj, exit, ERROR, "Hostname object is NULL");

    if(enable) {
        hostname_priv_t_ctor(hostname_obj);
        when_failed_trace(nm_open_addr_query(hostname_obj), exit, ERROR, "Failed to open query for hostname");
    }
exit:
    return;
}

amxd_status_t _hostname_removed(amxd_object_t* object,
                                UNUSED amxd_param_t* param,
                                amxd_action_t reason,
                                UNUSED const amxc_var_t* const args,
                                UNUSED amxc_var_t* const retval,
                                UNUSED void* priv) {

    amxd_status_t status = amxd_status_ok;

    if(reason != action_object_destroy) {
        status = amxd_status_function_not_implemented;
        goto exit;
    }
    dns_remove_hostname(amxd_object_get_name(object, AMXD_OBJECT_NAMED));
    cleanup_priv_data(object);

exit:
    return status;
}

void _toggle_hostname(UNUSED const char* const sig_name,
                      const amxc_var_t* const data,
                      UNUSED void* const priv
                      ) {
    amxd_object_t* hostname_obj = amxd_dm_signal_get_object(logical_get_dm(), data);
    bool enable = GETP_BOOL(data, "parameters.Enable.to");

    if(enable) {
        hostname_priv_t_ctor(hostname_obj);
        when_failed_trace(nm_open_addr_query(hostname_obj), exit, ERROR, "Failed to open address query for hostname");
    } else {
        const char* alias = amxd_object_get_name(hostname_obj, AMXD_OBJECT_NAMED);
        cleanup_priv_data(hostname_obj);
        when_failed_trace(dns_disable_hostname(alias),
                          exit, ERROR, "Failed to disable hostname %s", alias);
    }
exit:
    return;
}

void _name_changed(UNUSED const char* const sig_name,
                   const amxc_var_t* const data,
                   UNUSED void* const priv
                   ) {
    amxd_object_t* hostname_obj = amxd_dm_signal_get_object(logical_get_dm(), data);
    bool enabled = amxd_object_get_value(bool, hostname_obj, "Enable", NULL);

    if(enabled) {
        const char* alias = amxd_object_get_name(hostname_obj, AMXD_OBJECT_NAMED);
        const char* name = GETP_CHAR(data, "parameters.Name.to");
        amxc_var_t params;

        amxc_var_init(&params);
        amxc_var_set_type(&params, AMXC_VAR_ID_HTABLE);
        amxc_var_add_key(cstring_t, &params, "Alias", alias);
        amxc_var_add_key(cstring_t, &params, "Name", name);

        if(dns_set_hostname(&params) != 0) {
            SAH_TRACEZ_ERROR(ME, "Failed to change name of hostname %s", alias);
        }
        amxc_var_clean(&params);
    }
}

void _ip_version_changed(UNUSED const char* const sig_name,
                         const amxc_var_t* const data,
                         UNUSED void* const priv
                         ) {
    amxd_object_t* hostname_obj = amxd_dm_signal_get_object(logical_get_dm(), data);
    bool enabled = amxd_object_get_value(bool, hostname_obj, "Enable", NULL);

    if(enabled) {
        hostname_priv_t_ctor(hostname_obj);
        when_failed_trace(nm_open_addr_query(hostname_obj), exit, ERROR, "Failed to open query for hostname");
    }

exit:
    return;
}

void hostname_priv_t_ctor(amxd_object_t* hostname_obj) {
    hostname_priv_t* hostname_priv = NULL;

    when_null_trace(hostname_obj, exit, ERROR, "Hostname object is NULL");
    if(hostname_obj->priv != NULL) {
        SAH_TRACEZ_INFO(ME, "Hostname object already has private data");
        goto exit;
    }
    hostname_priv = calloc(1, sizeof(hostname_priv_t));
    when_null_trace(hostname_priv, exit, ERROR, "Failed to allocate memory for hostname private data");

    hostname_priv->hostname_obj = hostname_obj;
    hostname_obj->priv = hostname_priv;

exit:
    return;
}

void cleanup_priv_data(amxd_object_t* hostname_obj) {
    hostname_priv_t* hostname_priv = NULL;

    when_null_trace(hostname_obj, exit, INFO, "Hostname object is NULL");
    hostname_priv = (hostname_priv_t*) hostname_obj->priv;
    when_null_trace(hostname_priv, exit, INFO, "Hostname private data isn't allocated");

    netmodel_closeQuery(hostname_priv->nm_addr_query);
    free(hostname_priv);
    hostname_obj->priv = NULL;
exit:
    return;
}


