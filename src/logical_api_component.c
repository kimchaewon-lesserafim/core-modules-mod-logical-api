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
#include <stdio.h>
#include <stdlib.h>

#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <amxc/amxc.h>
#include <amxp/amxp.h>
#include <amxd/amxd_types.h>
#include <amxc/amxc_macros.h>
#include <amxb/amxb.h>

#include "logical_api_component.h"
#include "logical_api_utils.h"

#define ME "com-ctrl"

int component_set_bool(const char* component, amxb_bus_ctx_t* bus, const char* param, bool value) {
    SAH_TRACEZ_IN(ME);
    int rc = -1;
    amxc_var_t parameters;

    amxc_var_init(&parameters);

    when_null_trace(bus, exit, ERROR, "amxb_bus_ctx_t was empty");
    when_str_empty_trace(component, exit, WARNING, "No component provided for which to set boolean");

    SAH_TRACEZ_INFO(ME, "Set %s.%s to %d", component, param, value);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(bool, &parameters, param, value);

    rc = component_set_params(component, bus, &parameters);
    when_failed_trace(rc, exit, ERROR, "%s client set '%s' to '%d' failed with '%d'", component, param, value, rc);

exit:
    amxc_var_clean(&parameters);
    SAH_TRACEZ_OUT(ME);
    return rc;
}

int component_set_enable(const char* component, amxb_bus_ctx_t* bus, bool enable) {
    SAH_TRACEZ_IN(ME);
    int rv = component_set_bool(component, bus, "Enable", enable);
    SAH_TRACEZ_OUT(ME);
    return rv;
}

/**
   @brief
   Retrieves the datamodel path of an instance

   @param bus context
   @param query for example "DHCPv4.Client.[Interface=='Device.IP.Interface.2.']."
   @return string on success
           NULL pointer if failed
 */
char* component_get_path_instance(amxb_bus_ctx_t* bus,
                                  const char* query) {
    SAH_TRACEZ_IN(ME);
    amxc_var_t ret;
    const char* result = NULL;
    char* ret_str = NULL;
    amxc_string_t obj_path;
    int rv = -1;

    amxc_var_init(&ret);
    amxc_string_init(&obj_path, 0);

    if(query[strlen(query) - 1] != '.') { // amxb_get requires dot terminated path, so add dot if missing
        amxc_string_setf(&obj_path, "%s%s", query, ".");
        query = amxc_string_get(&obj_path, 0);
    }
    rv = amxb_get(bus, query, 0, &ret, 5);
    when_failed_trace(rv, exit, ERROR, "amxb_get(%s) failed: %d", query, rv);
    result = amxc_var_key(GETP_ARG(&ret, "0.0"));
    when_str_empty_trace(result, exit, INFO, "No results for '%s'", query);
    SAH_TRACEZ_INFO(ME, "%s returned %s", query, result);
    ret_str = strdup(result);

exit:
    amxc_var_clean(&ret);
    amxc_string_clean(&obj_path);
    SAH_TRACEZ_OUT(ME);
    return ret_str;
}

/**
   @brief
   Retrieves the datamodel paths of all instances matching the query

   @param bus context
   @param query for example "DHCPv4.Client.[Interface=='Device.IP.Interface.2.']."
   @return Variant containing a list of datamodel paths on success
           NULL pointer if failed
 */
amxc_var_t* component_get_path_instances(amxb_bus_ctx_t* bus,
                                         const char* query) {
    SAH_TRACEZ_IN(ME);
    amxc_var_t ret;
    amxc_var_t* list = NULL;
    const char* result = NULL;
    int rv = -1;

    amxc_var_init(&ret);

    rv = amxb_get(bus, query, 0, &ret, 5);
    when_failed_trace(rv, exit, ERROR, "amxb_get(%s) failed: %d", query, rv);

    result = amxc_var_key(GETP_ARG(&ret, "0.0"));
    when_str_empty_trace(result, exit, WARNING, "No results for '%s'", query);

    amxc_var_new(&list);
    amxc_var_set_type(list, AMXC_VAR_ID_LIST);
    amxc_var_for_each(var, GET_ARG(&ret, "0")) {
        amxc_var_add(cstring_t, list, amxc_var_key(var));
    }

exit:
    amxc_var_clean(&ret);
    SAH_TRACEZ_OUT(ME);
    return list;
}

char* component_add_instance(const char* object_path,
                             const char* alias,
                             amxc_var_t* parameter,
                             amxb_bus_ctx_t* bus) {
    SAH_TRACEZ_IN(ME);
    int rv = -1;
    const char* value = NULL;
    char* path = NULL;
    amxc_var_t ret;
    amxc_var_init(&ret);

    when_null_trace(bus, exit, ERROR, "No bus context provided");
    when_str_empty_trace(object_path, exit, ERROR, "No object path provided to add");

    rv = amxb_add(bus, object_path, 0, alias, parameter, &ret, 5);
    when_failed_trace(rv, exit, ERROR, "Failed to add instance to '%s', error '%d'", object_path, rv);
    value = GETP_CHAR(&ret, "0.path");
    if(value != NULL) {
        path = strdup(value);
    }

exit:
    amxc_var_clean(&ret);
    SAH_TRACEZ_OUT(ME);
    return path;
}

int component_set_str_param(const char* component, amxb_bus_ctx_t* bus, const char* param, const char* value) {
    SAH_TRACEZ_IN(ME);
    int rc = -1;
    amxc_var_t parameters;

    amxc_var_init(&parameters);

    when_null_trace(bus, exit, ERROR, "No bus context provided");
    when_str_empty_trace(component, exit, WARNING, "No component given from which to set string parameter");
    when_str_empty_trace(param, exit, WARNING, "No parameter given to set string parameter");
    when_null_trace(value, exit, WARNING, "No value provided to set");

    SAH_TRACEZ_INFO(ME, "'%s%s' = '%s'", component, param, value);
    amxc_var_set_type(&parameters, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &parameters, param, value);

    rc = component_set_params(component, bus, &parameters);

exit:
    amxc_var_clean(&parameters);
    SAH_TRACEZ_OUT(ME);
    return rc;
}

int component_del_instance(const char* object_path, amxb_bus_ctx_t* bus) {
    SAH_TRACEZ_IN(ME);
    int rc = -1;
    amxc_var_t ret;
    amxc_var_init(&ret);

    when_str_empty_status(object_path, exit, rc = 0); // If no path is provided, nothing needs to be deleted so we should return with an ok
    when_null_trace(bus, exit, ERROR, "No bus context provided");

    rc = amxb_del(bus, object_path, 0, NULL, &ret, 5);
    when_failed_trace(rc, exit, ERROR, "Could not delete instance %s", object_path);

exit:
    amxc_var_clean(&ret);
    SAH_TRACEZ_OUT(ME);
    return rc;
}

int component_get_param(amxc_var_t* ret_var, const char* component, amxb_bus_ctx_t* bus, const char* parameter) {
    SAH_TRACEZ_IN(ME);
    int rc = -1;
    amxc_string_t param_path;

    amxc_string_init(&param_path, 0);

    when_null_trace(bus, exit, ERROR, "No bus context provided");
    when_str_empty_trace(component, exit, WARNING, "No component given from which to fetch parameter");
    when_str_empty_trace(parameter, exit, WARNING, "No parameter given to fetch");

    amxc_string_setf(&param_path, "%s.%s", component, parameter);

    rc = amxb_get(bus, amxc_string_get(&param_path, 0), 0, ret_var, 3);
    when_failed_trace(rc, exit, ERROR, "Failed to get %s, error %d", amxc_string_get(&param_path, 0), rc);

exit:
    amxc_string_clean(&param_path);
    SAH_TRACEZ_OUT(ME);
    return rc;
}

int multiple_components_get_parameters(amxc_var_t* ret_var, const char* component, amxb_bus_ctx_t* bus) {
    SAH_TRACEZ_IN(ME);
    int rc = -1;
    amxc_string_t obj_path;

    amxc_string_init(&obj_path, 0);

    when_null_trace(bus, exit, ERROR, "No bus context provided");
    when_str_empty_trace(component, exit, WARNING, "No component given from which to fetch parameter");
    when_null_trace(ret_var, exit, ERROR, "No return variant given");

    if(component[strlen(component) - 1] != '.') { // amxb_get requires dot terminated path, so add dot if missing
        amxc_string_setf(&obj_path, "%s%s", component, ".");
        component = amxc_string_get(&obj_path, 0);
    }
    rc = amxb_get(bus, component, 0, ret_var, 3);
    when_failed_trace(rc, exit, ERROR, "Failed to get parameters for %s", component);

exit:
    amxc_string_clean(&obj_path);
    SAH_TRACEZ_OUT(ME);
    return rc;
}

int component_get_parameters(amxc_var_t* ret_var, const char* component, amxb_bus_ctx_t* bus) {
    SAH_TRACEZ_IN(ME);
    int rc = -1;
    amxc_var_t result;

    amxc_var_init(&result);

    when_null_trace(bus, exit, ERROR, "No bus context provided");
    when_str_empty_trace(component, exit, WARNING, "No component given from which to fetch parameter");
    when_null_trace(ret_var, exit, ERROR, "No return variant given");

    rc = multiple_components_get_parameters(&result, component, bus);
    when_failed_trace(rc, exit, ERROR, "Failed to get parameters for %s", component);
    rc = amxc_var_move(ret_var, GETP_ARG(&result, "0.0"));
    when_failed_trace(rc, exit, ERROR, "Failed to move contents to result var");

exit:
    amxc_var_clean(&result);
    SAH_TRACEZ_OUT(ME);
    return rc;
}

int component_set_params(const char* component, amxb_bus_ctx_t* bus, amxc_var_t* values) {
    SAH_TRACEZ_IN(ME);
    amxc_var_t ret;
    int rc = -1;
    amxc_string_t obj_path;

    amxc_var_init(&ret);
    amxc_string_init(&obj_path, 0);

    when_null_trace(bus, exit, ERROR, "No bus context provided");
    when_null_trace(values, exit, WARNING, "No data provided to set");
    when_str_empty_trace(component, exit, WARNING, "No component provided to set parameters");

    if(component[strlen(component) - 1] != '.') { // amxb_set requires dot terminated path, so add dot if missing
        amxc_string_setf(&obj_path, "%s%s", component, ".");
        component = amxc_string_get(&obj_path, 0);
    }
    rc = amxb_set(bus, component, values, &ret, 5);
    when_failed_trace(rc, exit, ERROR, "%s client set params failed with error code %d", component, rc);

exit:
    amxc_string_clean(&obj_path);
    amxc_var_clean(&ret);
    SAH_TRACEZ_OUT(ME);
    return rc;
}
