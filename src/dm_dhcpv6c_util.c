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

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "dm_dhcpv6client.h"
#include "dm_ip_get.h"
#include "firewall.h"

extern int duid_get(amxc_string_t* str_duid,
                    const char* if_name);

static void dm_dhcpv6c_add_sent_options(amxd_object_t* client,
                                        amxc_var_t* data) {

    amxc_var_t* var_opts = amxc_var_add_key(amxc_llist_t, data, "SentOption", NULL);
    amxc_llist_t options;
    amxc_llist_init(&options);

    amxd_object_resolve_pathf(client, &options, ".SentOption.*");
    amxc_llist_for_each(it, (&options)) {
        const char* path = amxc_string_get(amxc_string_from_llist_it(it), 0);
        amxd_object_t* obj = amxd_dm_findf(dhcpv6c_get_dm(), "%s", path);
        if(amxd_object_get_value(bool, obj, "Enable", NULL)) {
            amxc_var_t* option = amxc_var_add(amxc_htable_t, var_opts, NULL);
            char* value = amxd_object_get_value(cstring_t, obj, "Value", NULL);
            amxc_var_add_key(cstring_t, option, "Value", value);
            amxc_var_add_key(uint16_t, option, "Tag",
                             amxd_object_get_value(uint16_t, obj, "Tag", NULL));
            free(value);
        }
    }
    amxc_llist_clean(&options, amxc_string_list_it_free);
}

void dm_dhcpv6c_start_stop_client(amxd_object_t* client,
                                  const char* interface,
                                  bool start) {
    const char* func = start ? "start-dhcpv6c" : "stop-dhcpv6c";
    char* ifname = NULL;
    char* module = NULL;
    int retval = -1;
    amxc_var_t result;
    amxc_var_t data;

    amxc_var_init(&result);
    amxc_var_init(&data);
    when_null(client, exit);
    module = amxd_object_get_value(cstring_t, client, "Controller", NULL);
    when_str_empty(module, exit);
    ifname = dm_ip_get_ifname(interface);
    when_str_empty(ifname, exit);
    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &data, "Interface", interface);
    amxc_var_add_key(cstring_t, &data, "ifname", ifname);
    if(start == true) {
        char* reqopts = amxd_object_get_value(cstring_t, client, "RequestedOptions", NULL);
        amxc_var_add_key(cstring_t, &data, "RequestedOptions", reqopts);
        free(reqopts);
        dm_dhcpv6c_add_sent_options(client, &data);
    }

    retval = amxm_execute_function(module, module, func, &data, &result);
    if(retval != 0) {
        // if module exists, function should be implemented
        SAH_TRACEZ_WARNING(ME, "Mod %s, func '%s', returned %d",
                           module, func, retval);
    }
exit:
    amxc_var_clean(&result);
    amxc_var_clean(&data);
    free(ifname);
    free(module);
}

void dm_dhcpv6c_start(amxd_dm_t* dm) {
    amxd_object_t* dm_clients = amxd_dm_findf(dm, "DHCPv6.Client.");
    amxd_object_for_each(instance, itc, dm_clients) {
        amxc_string_t duid;
        amxd_object_t* client = amxc_container_of(itc, amxd_object_t, it);
        char* interface = amxd_object_get_value(cstring_t, client,
                                                "Interface", NULL);
        amxc_string_init(&duid, 0);
        if(duid_get(&duid, interface) == 0) {
            amxd_object_set_value(cstring_t, client,
                                  "DUID", amxc_string_get(&duid, 0));
        }
        if(amxd_object_get_value(bool, client, "Enable", NULL) == true) {
            firewall_open_dhcp_port(interface);
            dm_dhcpv6c_start_stop_client(client, interface, true);
        }
        free(interface);
        amxc_string_clean(&duid);
    }
}
