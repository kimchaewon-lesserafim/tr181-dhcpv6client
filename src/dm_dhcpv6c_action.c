/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2021 SoftAtHome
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <debug/sahtrace.h>

#include "dm_dhcpv6client.h"
#include "client_info.h"

amxd_status_t _dhcpv6c_check_is_empty_or_in(amxd_object_t* object,
                                            amxd_param_t* param,
                                            amxd_action_t reason,
                                            const amxc_var_t* const args,
                                            amxc_var_t* const retval,
                                            void* priv) {
    amxd_status_t rv = amxd_status_unknown_error;

    rv = amxd_action_param_check_is_in(object, param, reason,
                                       args, retval, priv);

    if(rv != amxd_status_ok) {
        char* input = amxc_var_dyncast(cstring_t, args);
        if((input == NULL) || (*input == 0)) {
            rv = amxd_status_ok;
        }
        free(input);
    }

    return rv;
}

amxd_status_t _object_delete(amxd_object_t* object,
                             UNUSED amxd_param_t* param,
                             amxd_action_t reason,
                             UNUSED const amxc_var_t* const args,
                             UNUSED amxc_var_t* const retval,
                             UNUSED void* priv) {
    amxd_status_t rv = amxd_status_invalid_action;
    uint32_t instances = amxd_object_get_instance_count(object);

    when_false(reason == action_object_del_inst, exit);

    if(instances > 1) {
        rv = amxd_status_ok;
    }

exit:
    SAH_TRACEZ_INFO(ME, "%d instance(s) of object %s, (reason %d), retval %d",
                    instances, object->name, reason, rv);

    return rv;
}

amxd_status_t _client_object_delete(amxd_object_t* object,
                                    amxd_param_t* param,
                                    amxd_action_t reason,
                                    const amxc_var_t* const args,
                                    amxc_var_t* const retval,
                                    void* priv) {
    if(object != NULL) {
        client_info_clear((client_info_t*) object->priv);
        object->priv = NULL;
    }
    return amxd_action_object_destroy(object, param, reason, args, retval, priv);
}

amxd_status_t _client_renew(amxd_object_t* object,
                            UNUSED amxd_param_t* param,
                            amxd_action_t reason,
                            const amxc_var_t* const args,
                            amxc_var_t* const retval,
                            UNUSED void* priv) {
    int ret = 1;
    amxd_status_t status = amxd_status_ok;
    amxd_object_t* dm_client = NULL;
    bool renew_enabled = false;
    amxc_var_t params;
    amxc_var_t data;
    amxc_var_t func_retval;
    char* mod_name = NULL;
    char* interface = NULL;

    if(reason != action_param_write) {
        return amxd_status_function_not_implemented;
    }

    amxc_var_init(&data);
    amxc_var_init(&params);
    amxc_var_init(&func_retval);
    amxd_object_get_params(object, &params, amxd_dm_access_public);

    dm_client = amxd_dm_findf(dhcpv6c_get_dm(), "DHCPv6Client.Client.%s.",
                              GET_CHAR(&params, "Alias"));
    when_null(dm_client, exit);
    mod_name = amxd_object_get_value(cstring_t, dm_client, "Controller", NULL);
    interface = amxd_object_get_value(cstring_t, dm_client, "Interface", NULL);
    renew_enabled = amxc_var_dyncast(bool, args);
    when_false(renew_enabled, exit);
    when_str_empty(mod_name, exit);
    when_str_empty(interface, exit);
    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &data, "Interface", interface);

    if(GET_BOOL(&params, "Enable") == false) {
        // Do nothing if DHCPv6 client is disabled
        SAH_TRACEZ_INFO(ME, "func renew for %s disabled", interface);
    } else {
        ret = amxm_execute_function(mod_name, mod_name, "renew-dhcpv6c",
                                    &data, &func_retval);
        SAH_TRACEZ_INFO(ME, "%s renew for %s returned %d", mod_name,
                        interface, ret);
        if(ret != 0) {
            status = amxd_status_unknown_error;
        }
    }

exit:
    amxc_var_set(int32_t, retval, ret);
    free(mod_name);
    free(interface);
    amxc_var_clean(&data);
    amxc_var_clean(&params);
    amxc_var_clean(&func_retval);
    return status;
}
