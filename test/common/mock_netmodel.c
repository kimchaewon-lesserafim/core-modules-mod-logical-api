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
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>
#include <amxd/amxd_dm.h>
#include <amxc/amxc_macros.h>

#include "mock_netmodel.h"
#include "logical_api.h"
#include "logical_api_component.h"
#include "logical_api_utils.h"

netmodel_query_t* __wrap_netmodel_openQuery_getAddrs(UNUSED const char* intf,
                                                     UNUSED const char* subscriber,
                                                     UNUSED const char* flag,
                                                     UNUSED const char* traverse,
                                                     UNUSED amxp_slot_fn_t handler,
                                                     void* userdata) {
    netmodel_query_t* q;
    amxc_var_t result;

    q = malloc(sizeof(netmodel_query_t*));

    amxc_var_init(&result);
    handler(NULL, &result, userdata);
    amxc_var_clean(&result);
    return q;
}

amxc_var_t* __wrap_netmodel_getParameters(const char* intf,
                                          UNUSED const char* name,
                                          const char* flag,
                                          UNUSED const char* traverse) {
    amxc_var_t* ret = NULL;
    amxd_object_t* logical_obj = amxd_dm_findf(logical_get_dm(), intf);
    char* ip_intf = NULL;

    when_null(logical_obj, exit);
    amxc_var_new(&ret);
    amxc_var_set_type(ret, AMXC_VAR_ID_HTABLE);
    ip_intf = amxd_object_get_value(cstring_t, logical_obj, "LowerLayers", NULL);

    if(strcmp(flag, "ip") == 0) {
        amxc_var_add_key(cstring_t, ret, "IPInterface", ip_intf);
    } else if(strcmp(flag, "eth_link") == 0) {
        amxc_var_t eth_link_intf;
        amxc_var_init(&eth_link_intf);

        component_get_param(&eth_link_intf, ip_intf, ip_get_context(), "LowerLayers");
        amxc_var_add_key(cstring_t, ret, "EthernetLinkInterface", GETP_CHAR(&eth_link_intf, "0.0.LowerLayers"));
        amxc_var_clean(&eth_link_intf);
    } else if(strcmp(flag, "bridge") == 0) {
        amxc_var_t eth_link_intf;
        amxc_var_t bridge_intf;
        amxc_var_init(&eth_link_intf);
        amxc_var_init(&bridge_intf);

        component_get_param(&eth_link_intf, ip_intf, ip_get_context(), "LowerLayers");
        component_get_param(&bridge_intf, GETP_CHAR(&eth_link_intf, "0.0.LowerLayers"), ethernet_get_context(), "LowerLayers");

        amxc_var_add_key(cstring_t, ret, "BridgeInterface", GETP_CHAR(&bridge_intf, "0.0.LowerLayers"));
        amxc_var_clean(&eth_link_intf);
        amxc_var_clean(&bridge_intf);
    }

exit:
    free(ip_intf);
    return ret;
}

void __wrap_netmodel_closeQuery(netmodel_query_t* query) {
    free(query);
}