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
#include <string.h>
#include <stdlib.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>

#include "logical_api.h"
#include "logical_api_mib.h"

#define ME "logical-api-mib"
#define OBJ_ADDED_EXPR "notification in ['dm:instance-added'] && contains('parameters.Tags')"
#define OBJ_CHANGED_EXPR "notification in ['dm:object-changed'] && contains('parameters.Tags')"

static void intf_added_cb(UNUSED const char* const sig_name, const amxc_var_t* const data, UNUSED void* const priv) {
    amxd_object_t* event_obj = amxd_dm_signal_get_object(logical_get_dm(), data);
    amxd_object_t* intf_obj = amxd_object_get_instance(event_obj, NULL, GET_UINT32(data, "index"));

    update_mibs(intf_obj);
    return;

}

static void intf_changed_cb(UNUSED const char* const sig_name, const amxc_var_t* const data, UNUSED void* const priv) {
    amxd_object_t* intf_obj = amxd_dm_signal_get_object(logical_get_dm(), data);
    update_mibs(intf_obj);
    return;
}

void subscribe_to_logical_intfs(void) {
    amxb_bus_ctx_t* logical_ctx = logical_get_context();
    when_null_trace(logical_ctx, exit, ERROR, "Could not find Logical context");

    when_failed_trace(amxb_subscribe(logical_ctx, "Logical.Interface.", OBJ_ADDED_EXPR, intf_added_cb, NULL),
                      exit, ERROR, "Failed to subscribe on the creation of logical interfaces");
    when_failed_trace(amxb_subscribe(logical_ctx, "Logical.Interface.", OBJ_CHANGED_EXPR, intf_changed_cb, NULL),
                      exit, ERROR, "Failed to subscribe on the modification of the Tags parameter of logical interfaces");
exit:
    return;
}


static amxc_set_t* get_intf_tags(amxd_object_t* intf_obj) {
    amxc_set_t* tags = NULL;
    char* tags_ssv = NULL;

    when_null_trace(intf_obj, exit, ERROR, "Cannot get Tags, interface object is NULL");
    tags_ssv = amxd_object_get_value(cstring_t, intf_obj, "Tags", NULL);
    when_str_empty_trace(tags_ssv, exit, ERROR, "No tags found on interface %s", amxd_object_get_name(intf_obj, AMXD_OBJECT_NAMED));

    when_failed_trace(amxc_set_new(&tags, false), exit, ERROR, "Failed to allocate memory for Tags set");
    when_failed_trace(amxc_set_parse(tags, tags_ssv), exit, ERROR, "Failed to parse %s into set", tags_ssv);

exit:
    free(tags_ssv);
    return tags;
}

static amxp_expr_status_t custom_field_fetcher(UNUSED amxp_expr_t* expr,
                                               amxc_var_t* value,
                                               const char* path,
                                               void* priv) {
    amxp_expr_status_t status = amxp_expr_status_unknown_error;
    amxd_object_t* intf_obj = (amxd_object_t*) priv;
    amxc_set_t* tags = get_intf_tags(intf_obj);

    amxc_var_set(bool, value, amxc_set_has_flag(tags, path));
    status = amxp_expr_status_ok;

    amxc_set_delete(&tags);
    return status;
}

static bool intf_matches(amxd_object_t* intf,
                         amxp_expr_t* expression) {
    return amxp_expr_evaluate(expression, custom_field_fetcher, intf, NULL);
}

void update_mibs(amxd_object_t* object) {
    amxo_parser_apply_mibs(logical_get_parser(), object, intf_matches);
}

