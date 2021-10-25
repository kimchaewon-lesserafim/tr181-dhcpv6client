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

#include "mod_odhcp6c.h"
#include "odhcp6c_list.h"
#include "odhcp6c_actions.h"
#include "interfaces.h"

static int odhcp6c_start_process(amxp_subproc_t* subproc,
                                 const char* phys_interf) {
    int retval = -1;
    const char* cmd[] = {
        "odhcp6c",
        "-v",
        "-f",
        "-s",
        "/etc/amx/tr181-dhcpv6client/odhcpv6c-script.sh",
        "-P0",
        "-t120",
        phys_interf,
        NULL
    };
    retval = amxp_subproc_vstart(subproc, (char**) cmd);
    SAH_TRACEZ_INFO(ME, "amxp_subproc_vstart (%s) ret %d", cmd[0], retval);

    return retval;
}

/**
   @brief
   Start a DHCPv6 client

   @param function_name function name
   @param args { Interface = "IP.Interface.2", ifname = "eth0" }
   @param ret status value, 0 if ok
   @return Always 0
 */
static int odhcp6c_start(UNUSED const char* function_name,
                         amxc_var_t* args,
                         amxc_var_t* ret) {
    amxp_subproc_t* subproc = NULL;
    int retval = -1;
    const char* interface = GET_CHAR(args, "Interface");
    const char* ifname = GET_CHAR(args, "ifname");
    SAH_TRACEZ_INFO(ME, "Interface %s, ifname %s", interface, ifname);
    when_str_empty(interface, exit);
    when_str_empty(ifname, exit);

    interfaces_add(interface, ifname);
    amxp_subproc_new(&subproc);
    if(odhcp6c_list_add(subproc, interface) != 0) {
        amxp_subproc_delete(&subproc);
        goto exit;
    }
    retval = odhcp6c_start_process(subproc, ifname);
exit:
    amxc_var_set(int32_t, ret, retval);
    return 0;
}

/**
   @brief
   Stop DHCPv6 client

   @param function_name function name
   @param args { Interface = "IP.Interface.2." }
   @param ret status value, 0 if ok
   @return Always 0
 */
static int odhcp6c_stop(UNUSED const char* function_name,
                        amxc_var_t* args,
                        amxc_var_t* ret) {
    const char* interface = GET_CHAR(args, "Interface");
    int retval = -2;
    when_str_empty(interface, exit);
    retval = odhcp6c_list_delete(interface);
exit:
    SAH_TRACEZ_INFO(ME, "Return value %d", retval);
    amxc_var_set(int32_t, ret, retval);
    return 0;
}

/**
   @brief
   Function called by script

   @param function_name function name
   @param args { phys_interf = "eth0",  action = see odhcp6c_actions.c}
   @param ret 0 (success) or -1 (error occured)
   @return Always 0
 */
static int odhcp6c_script(UNUSED const char* function_name,
                          amxc_var_t* args,
                          amxc_var_t* ret) {
    const char* ifname = GET_CHAR(args, "phys_interf");
    const char* action = GET_CHAR(args, "action");
    const char* interface = interfaces_get_name(ifname);
    int retval = -1;

    SAH_TRACEZ_INFO(ME, "Interface %s ifname %s, action %s", interface, ifname, action);
    when_str_empty(interface, exit);
    when_str_empty(action, exit);

    retval = actions_handler(interface, action, args);
exit:
    amxc_var_set(int32_t, ret, retval);
    return 0;
}

/**
   @brief
   Renew lease of one DHCPv6 client

   @param function_name function name
   @param args { Interface = "IP.Interface.2." }
   @param ret not used
   @return Always 0
 */
static int odhcp6c_renew(UNUSED const char* function_name,
                         amxc_var_t* args,
                         UNUSED amxc_var_t* ret) {
    const char* interface = GET_CHAR(args, "Interface");
    amxp_subproc_t* subproc = odhcp6c_list_find(interface);
    SAH_TRACEZ_INFO(ME, "Started %s", (subproc != NULL) ? "true" : "false");
    // TODO complete function
    return 0;
}

static void odhcp6c_delete_callback(odhcp6c_t* odhcp6c) {
    SAH_TRACEZ_INFO(ME, "Interface %s, kill odhcp6c", odhcp6c->interface);
    if(odhcp6c->subproc != 0) {
        amxp_subproc_kill(odhcp6c->subproc, SIGTERM);
        if(amxp_subproc_wait(odhcp6c->subproc, 500) == 1) {
            // Still running after 500ms...
            amxp_subproc_kill(odhcp6c->subproc, SIGKILL);
        }
        amxp_subproc_delete(&odhcp6c->subproc);
    }
    free(odhcp6c->interface);
    odhcp6c->interface = NULL;
}

static AMXM_CONSTRUCTOR mod_odhcp6c_start(void) {
    amxm_shared_object_t* so = amxm_so_get_current();
    amxm_module_t* mod = NULL;

    SAH_TRACEZ_INFO(ME, "Start %s", "mod-odhcp6c");

    amxm_module_register(&mod, so, MOD_ODHCP6C);
    amxm_module_add_function(mod, "start-dhcpv6c", odhcp6c_start);
    amxm_module_add_function(mod, "stop-dhcpv6c", odhcp6c_stop);
    amxm_module_add_function(mod, "odhcp6c-script", odhcp6c_script);
    amxm_module_add_function(mod, "renew-dhcpv6c", odhcp6c_renew);

    odhcp6c_list_init(odhcp6c_delete_callback);
    interfaces_init();
    return 0;
}

static AMXM_DESTRUCTOR mod_odhcp6c_stop(void) {
    SAH_TRACEZ_INFO(ME, "Stop %s", "mod-odhcp6c");

    odhcp6c_list_delete_all();
    interfaces_cleanup();
    return 0;
}
