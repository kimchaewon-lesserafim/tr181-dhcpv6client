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
#include <errno.h>

#include "mod_odhcp6c.h"
#include "odhcp6c_list.h"
#include "odhcp6c_actions.h"
#include "v4v6option.h"

static int odhcp6c_start_process(amxp_subproc_t* subproc,
                                 const char* phys_interf,
                                 const char* req_opt,
                                 amxc_array_t* sent_opts) {
    int retval = -1;
    uint32_t index = 0;
    size_t nr_sent_opts = amxc_array_size(sent_opts); // returns 0 if ptr is NULL
    size_t nr_args = 11 + 2 * nr_sent_opts + ((req_opt == NULL) ? 0 : 2);
    amxc_array_t cmd;

    amxc_array_init(&cmd, nr_args);
    amxc_array_append_data(&cmd, (void*) "odhcp6c");
    amxc_array_append_data(&cmd, (void*) "-v");
    amxc_array_append_data(&cmd, (void*) "-f");
    amxc_array_append_data(&cmd, (void*) "-s");
    amxc_array_append_data(&cmd, (void*) "/etc/amx/tr181-dhcpv6client/odhcpv6c-script.sh");
    amxc_array_append_data(&cmd, (void*) "-P0");
    amxc_array_append_data(&cmd, (void*) "-t120");
    amxc_array_append_data(&cmd, (void*) phys_interf);
    amxc_array_append_data(&cmd, (void*) "-R");
    if(req_opt != NULL) {
        amxc_array_append_data(&cmd, (void*) "-r");
        amxc_array_append_data(&cmd, (void*) req_opt);
    }
    while(nr_sent_opts > 0) {
        amxc_array_append_data(&cmd, (void*) "-x");
        amxc_array_append_data(&cmd, amxc_array_get_data_at(sent_opts, index));
        index++;
        nr_sent_opts--;
    }
    retval = amxp_subproc_astart(subproc, &cmd);
    SAH_TRACEZ_INFO(ME, "amxp_subproc_astart (odhcp6c %s, pid %d) ret %d", phys_interf,
                    subproc->pid, retval);
    amxc_array_clean(&cmd, NULL);
    return retval;
}

static void odhcp6c_set_sent_options(amxc_var_t* opts,
                                     amxc_array_t* array) {
    size_t size = 0;
    when_null_trace(opts, exit, ERROR, "No SentOption defined");

    amxc_var_for_each(var, opts) {
        size++;
    }
    amxc_array_grow(array, size);
    amxc_var_for_each(var, opts) {
        amxc_var_t* parsed_info = NULL;
        uint32_t length = 0;
        uint16_t tag = (uint16_t) GET_UINT32(var, "Tag");
        char* param_value = NULL;
        char* str = NULL;
        unsigned char* option = dhcpoption_option_convert2bin(GET_CHAR(var, "Value"), &length);
        amxc_var_new(&parsed_info);
        // Convert binary buffer to string(s) (amxc_var_t)
        dhcpoption_v6parse(parsed_info, tag, length, option);
        free(option);
        param_value = amxc_var_dyncast(cstring_t, parsed_info);
        amxc_var_delete(&parsed_info);

        length = 7 + strlen(param_value);
        str = (char*) calloc(1, length);
        sprintf(str, "%u:%s", tag, param_value);
        free(param_value);
        // memory of 'str'' is freed when cleaning up array
        amxc_array_append_data(array, (void*) str);
    }
exit:
    return;
}

static void odhcp6c_free_array_item(amxc_array_it_t* it) {
    free(it->data);
    it->data = NULL;
}

static void odhcp6c_misconfigured(const char* interface) {
    int retval = -1;
    amxc_var_t data;
    amxc_var_t ret;

    amxc_var_init(&data);
    amxc_var_init(&ret);
    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &data, "Interface", interface);

    retval = amxm_execute_function(NULL, MOD_CORE, "client-misconfigured", &data, &ret);
    SAH_TRACEZ_INFO(ME, "Fnc \"client-misconfigured\" returned %d", retval);

    amxc_var_clean(&data);
    amxc_var_clean(&ret);
}

void odhcp6c_client_stopped(const char* interface) {
    int retval = -1;
    amxc_var_t data;
    amxc_var_t ret;

    amxc_var_init(&data);
    amxc_var_init(&ret);
    when_str_empty_trace(interface, exit, ERROR, "Interface path missing");
    amxc_var_set_type(&data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &data, "Interface", interface);

    retval = amxm_execute_function(NULL, MOD_CORE, "client-stopped", &data, &ret);
    SAH_TRACEZ_INFO(ME, "Fnc \"client-stopped\" returned %d", retval);

    amxc_var_clean(&data);
    amxc_var_clean(&ret);
exit:
    return;
}

static void odhcp6c_stop_handler(UNUSED const char* const sig_name,
                                 UNUSED const amxc_var_t* const data,
                                 void* const priv) {
    odhcp6c_t* odhcp6c = (odhcp6c_t*) priv;
    int exit_code = 0;
    int retval = -1;
    when_null_trace(odhcp6c, exit, ERROR, "No valid data");
    when_str_empty_trace(odhcp6c->interface, exit, ERROR, "No interface name found");
    when_null_trace(odhcp6c->subproc, remove, INFO, "%s: Already stopped for %s",
                    odhcp6c->interface, odhcp6c->ifname);
    exit_code = amxp_subproc_get_exitstatus(odhcp6c->subproc);

    if(exit_code != 0) {
        // signal error to plugin..
        SAH_TRACEZ_ERROR(ME, "%s: odhcp6c exited, code %d",
                         odhcp6c->interface, exit_code);
        odhcp6c_misconfigured(odhcp6c->interface);
    } else {
        SAH_TRACEZ_INFO(ME, "%s: odhcp6c for %s exited without errors",
                        odhcp6c->interface, odhcp6c->ifname);
        odhcp6c_client_stopped(odhcp6c->interface);
    }
    retval = amxp_subproc_delete(&odhcp6c->subproc);
    when_false_trace(retval == 0, exit, ERROR, "Failed to remove subproc");
    odhcp6c->subproc = NULL;
remove:
    odhcp6c_list_delete(odhcp6c->interface);
exit:
    return;
}

static void odhcp6c_timer_cb (UNUSED amxp_timer_t* timer,
                              void* priv) {
    odhcp6c_t* odhcp6c = (odhcp6c_t*) priv;
    int retval = -1;
    when_null_trace(odhcp6c, exit, ERROR, "Already stopped");
    when_null_trace(odhcp6c->subproc, exit, ERROR, "Already stopped");
    when_null_trace(odhcp6c->interface, exit, ERROR, "Bad interface value");
    when_false_trace((odhcp6c->subproc->pid > 0), exit, ERROR, "No valid pid");

    SAH_TRACEZ_ERROR(ME, "RUBENd odhcp6c_timer_cb called, timer was given %d", (timer == NULL ? 1 : 0));

    if(kill(odhcp6c->subproc->pid, 0) != 0) {
        odhcp6c_client_stopped(odhcp6c->interface);

        // odhcp6c process is still running, kill it
        SAH_TRACEZ_ERROR(ME, "odhcp6c[%d] still running, killing it", odhcp6c->subproc->pid);
        amxp_slot_disconnect_signal_with_priv(NULL, "stop", odhcp6c_stop_handler, (void*) odhcp6c);
        when_false_trace((odhcp6c->subproc->pid > 0), exit, ERROR, "No valid pid");
        SAH_TRACEZ_ERROR(ME, "RUBENd SIGKILL");
        retval = kill(odhcp6c->subproc->pid, SIGKILL);
        when_false_trace(retval == 0, exit, ERROR, "Failed to kill the odhcp6c process for %s", odhcp6c->interface);
        amxp_subproc_delete(&odhcp6c->subproc);
        odhcp6c->subproc = NULL;
        odhcp6c_list_delete(odhcp6c->interface);
    } else {
        SAH_TRACEZ_INFO(ME, "%s: odhcp6c for %s stopped", odhcp6c->interface, odhcp6c->ifname);
    }
exit:
    return;
}

static void odhcp6c_kill_process_cb(odhcp6c_t* odhcp6c) {
    int retval = -1;
    when_null_trace(odhcp6c, exit, ERROR, "null pointer for odhcp6c");
    when_null_trace(odhcp6c->subproc, exit, ERROR, "null pointer for subproc");
    when_null_trace(odhcp6c->interface, exit, ERROR, "null pointer for interface");
    when_false_trace((odhcp6c->subproc->pid > 0), exit, ERROR, "No valid pid");
    SAH_TRACEZ_INFO(ME, "%s: kill odhcp6c[%d] for %s", odhcp6c->interface,
                    odhcp6c->subproc->pid, odhcp6c->ifname);
    amxp_slot_disconnect_signal_with_priv(NULL, "stop", odhcp6c_stop_handler,
                                          (void*) odhcp6c);
    odhcp6c_client_stopped(odhcp6c->interface);
    SAH_TRACEZ_ERROR(ME, "RUBENd SIGKILL");
    kill(odhcp6c->subproc->pid, SIGKILL);
    retval = amxp_subproc_delete(&odhcp6c->subproc);
    when_false_trace(retval == 0, exit, ERROR, "Failed remove the subproc for %s", odhcp6c->interface);
    odhcp6c->subproc = NULL;
exit:
    return;
}

/**
   @brief
   Start a DHCPv6 client

   @param function_name function name
   @param args { Interface = "IP.Interface.2", ifname = "eth0",
                 SentOption [ {Tag = 111,  Value = "" },...],
                 RequestedOptions = "" }
   @param ret status value, 0 if ok
   @return Always 0
 */
int odhcp6c_start(UNUSED const char* function_name,
                  amxc_var_t* args,
                  amxc_var_t* ret) {
    amxp_subproc_t* subproc = NULL;
    amxc_array_t array_opts;
    odhcp6c_t* odhcp6c = NULL;
    int retval = -1;
    const char* interface = GET_CHAR(args, "Interface");
    const char* ifname = GET_CHAR(args, "ifname");
    const char* reqoptions = GET_CHAR(args, "RequestedOptions");
    const char* reqopts = NULL;

    SAH_TRACEZ_INFO(ME, "Interface %s, ifname %s", interface, ifname);
    when_str_empty(interface, exit);
    when_str_empty(ifname, exit);
    odhcp6c = odhcp6c_list_find(interface);
    if(odhcp6c != NULL) {
        SAH_TRACEZ_ERROR(ME, "odhcp6c start called, before it was cleaned up -> call manually (%s %s)", interface, odhcp6c->ifname);
        retval = amxp_timer_stop(odhcp6c->timer);
        when_false_trace(retval == 0, exit, ERROR, "Failed to stop the amxp timer");
        odhcp6c_timer_cb(NULL, (void*) odhcp6c);
    }
    retval = amxp_subproc_new(&subproc);
    when_false_trace(retval == 0, exit, ERROR, "Failed to init subproc");
    if(odhcp6c_list_add(subproc, interface, ifname, odhcp6c_timer_cb) == NULL) {
        SAH_TRACEZ_ERROR(ME, "Failed to add item to the odhcp6c list");
        retval = amxp_subproc_delete(&subproc);
        when_false_trace(retval == 0, exit, ERROR, "Failed to remove subproc");
        odhcp6c->subproc = NULL;
        goto exit;
    }
    retval = amxp_slot_connect(amxp_subproc_get_sigmngr(subproc), "stop", NULL,
                      odhcp6c_stop_handler, (void*) odhcp6c_list_find(interface));
    when_false_trace(retval == 0, exit, ERROR, "Failed to execute amxp_slot_connect");
    amxc_array_init(&array_opts, 0);
    odhcp6c_set_sent_options(GETP_ARG(args, "SentOption"), &array_opts);

    if(str_empty(reqoptions) == false) {
        reqopts = reqoptions;
    }
    retval = odhcp6c_start_process(subproc, ifname, reqopts, &array_opts);
    amxc_array_clean(&array_opts, odhcp6c_free_array_item);
exit:
    amxc_var_set(int32_t, ret, retval);
    return 0;
}

static int odhcp6c_stop_component(const char* interface) {
    int retval = -3;
    odhcp6c_t* odhcp6c = odhcp6c_list_find(interface);
    when_null_trace(odhcp6c, exit, ERROR, "odhcp6c for %s" \
                    " not found", interface);
    when_null_trace(odhcp6c->subproc, exit, ERROR, "subproc for %s" \
                    " not found", interface);
    when_false_trace((odhcp6c->subproc->pid > 0), exit, ERROR, "No valid pid");

    SAH_TRACEZ_INFO(ME, "Terminate odhcp6c[%d] for %s (%s)", odhcp6c->subproc->pid,
                    odhcp6c->ifname, interface);
    retval = kill(odhcp6c->subproc->pid, SIGTERM);
    when_false_trace(retval == 0, exit, ERROR, "Failed to kill the odhcp6c process for %s", interface);
    // Start 500 ms timer to verify if odhcp6c has really stopped
    retval = amxp_timer_start(odhcp6c->timer, 500);
    when_false_trace(retval == 0, exit, ERROR, "Failed to start the amxp timer for %s", interface);
exit:
    return retval;
}

/**
   @brief
   Stop DHCPv6 client

   @param function_name function name
   @param args { Interface = "IP.Interface.2." }
   @param ret status value, 0 if ok
   @return 0 if success
 */
int odhcp6c_stop(UNUSED const char* function_name,
                 amxc_var_t* args,
                 amxc_var_t* ret) {
    const char* interface = GET_CHAR(args, "Interface");
    int retval = -2;
    when_str_empty_trace(interface, exit, ERROR, "Could not find the interface parameter");
    retval = odhcp6c_stop_component(interface);
exit:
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
int odhcp6c_script(UNUSED const char* function_name,
                   amxc_var_t* args,
                   amxc_var_t* ret) {
    const char* ifname = GET_CHAR(args, "phys_interf");
    const char* action = GET_CHAR(args, "action");
    int retval = -1;
    odhcp6c_t* odhcp = odhcp6c_list_find_intf(ifname);
    when_null_trace(odhcp, exit, ERROR, "odhcp6c info for %s not found", ifname);

    SAH_TRACEZ_INFO(ME, "Interface %s ifname %s, action %s", odhcp->interface, ifname, action);
    when_str_empty(action, exit);

    retval = actions_handler(odhcp->interface, action, args);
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
int odhcp6c_renew(UNUSED const char* function_name,
                  amxc_var_t* args,
                  UNUSED amxc_var_t* ret) {
    const char* interface = GET_CHAR(args, "Interface");
    odhcp6c_t* odhcp6c = odhcp6c_list_find(interface);
    when_null_trace(odhcp6c, exit, ERROR, "odhcp6c info for %s not found", interface);
    when_null_trace(odhcp6c->subproc, exit, ERROR,
                    "subproc info for %s not found", interface);
    when_false_trace((odhcp6c->subproc->pid > 0), exit, ERROR, "No valid pid");

    SAH_TRACEZ_INFO(ME, "Sent SIGUSR1 to odhcp6c[%d] (%s)",
                    odhcp6c->subproc->pid, odhcp6c->ifname);
    kill(odhcp6c->subproc->pid, SIGUSR1);
exit:
    return 0;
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

    odhcp6c_list_init();
    return 0;
}

static AMXM_DESTRUCTOR mod_odhcp6c_stop(void) {
    SAH_TRACEZ_INFO(ME, "Stop %s", "mod-odhcp6c");
    amxp_timers_enable(false);
    odhcp6c_list_all(odhcp6c_kill_process_cb);
    odhcp6c_list_delete_all();
    return 0;
}
