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
#include <debug/sahtrace_macros.h>

#include "client_info.h"
#include "dm_dhcpv6client.h"
#include "dm_client_duid.h"

#define ME "dhcpv6c"

#define str_empty(str) (((str) == NULL) || (*(str) == 0))

static void client_isup_netmodel_cb(UNUSED const char* sig_name,
                                    const amxc_var_t* data,
                                    void* priv) {
    client_info_t* info = (client_info_t*) priv;
    const char* intf_name = NULL;

    when_null(data, exit);
    when_null(info, exit);
    when_null(info->obj, exit);

    intf_name = amxc_var_constcast(cstring_t, data);
    SAH_TRACEZ_INFO(ME, "intf_path %s: intf_name %s -> %s",
                    info->intf_path, info->intf_name, intf_name);

    when_null_trace(info->intf_name, update, INFO, "No interface previously set so backend not started");

    // If interface is not up, start the timer to stop the backend
    if(str_empty(intf_name)) {
        int32_t time = amxd_object_get_value(int32_t, info->obj, "ResetOnPhysDownTimeout", NULL);
        SAH_TRACEZ_INFO(ME, "%s stopping client on intf %s", info->intf_path, info->intf_name);
        amxp_timer_stop(info->timer_physdown);

        if(time > 0) {
            SAH_TRACEZ_INFO(ME, "Timer started");
            amxp_timer_start(info->timer_physdown, time);
        }
        // directly shutdown if timer == 0
        if(time == 0) {
            SAH_TRACEZ_INFO(ME, "Directly stopped");
            dm_dhcpv6c_start_stop_client(info, false);
        }
        // otherwise, never shutdown
    } else {
        // If interface name have changed stop backend
        when_false_trace(strcmp(info->intf_name, intf_name) != 0, exit, INFO, "No change in interface name");
        SAH_TRACEZ_INFO(ME, "Directly stopped to be restarted");
        dm_dhcpv6c_start_stop_client(info, false);
    }
    free(info->intf_name);
    info->intf_name = NULL;

update:
    if(!str_empty(intf_name)) {
        amxp_timer_stop(info->timer_physdown);

        info->intf_name = strdup(intf_name);
        dm_dhcpv6c_start(info);
    }

exit:
    return;
}

static void client_managed_flag_netmodel_cb(UNUSED const char* sig_name,
                                            const amxc_var_t* data,
                                            void* priv) {
    client_info_t* info = (client_info_t*) priv;
    when_null_trace(info, exit, ERROR, "DHCPv6Client private info struct is NULL");
    when_null_trace(info->obj, exit, ERROR, "Private info does not have a valid client object");

    info->ra_info.ra_managed_flag = GET_BOOL(data, NULL);
    SAH_TRACEZ_INFO(ME, "Received Managed flag value of %u", info->ra_info.ra_other_flag);

    // Only update the backend if the interface name is known and if we want to request IA_NA or IA_PD.
    if(!str_empty(info->intf_name) &&
       (amxd_object_get_value(bool, info->obj, "RequestAddresses", NULL) ||
        amxd_object_get_value(bool, info->obj, "RequestPrefixes", NULL))) {
        dm_dhcpv6c_start_stop_client(info, false);
        dm_dhcpv6c_start(info);
    }
exit:
    return;
}

static void client_other_flag_netmodel_cb(UNUSED const char* sig_name,
                                          const amxc_var_t* data,
                                          void* priv) {
    client_info_t* info = (client_info_t*) priv;
    when_null_trace(info, exit, ERROR, "DHCPv6Client private info struct is NULL");
    when_null_trace(info->obj, exit, ERROR, "Private info does not have a valid client object");

    info->ra_info.ra_other_flag = GET_BOOL(data, NULL);
    SAH_TRACEZ_INFO(ME, "Received OtherConfig flag value of %u", info->ra_info.ra_other_flag);

    // Only update the backend if the interface name is known and if we want to request IA_PD.
    if(!str_empty(info->intf_name) && amxd_object_get_value(bool, info->obj, "RequestPrefixes", NULL)) {
        dm_dhcpv6c_start_stop_client(info, false);
        dm_dhcpv6c_start(info);
    }
exit:
    return;
}

static void client_intf_netmodel_cb(UNUSED const char* sig_name,
                                    const amxc_var_t* data,
                                    void* priv) {
    client_info_t* info = (client_info_t*) priv;
    const char* intf_name = NULL;
    const char* ll_addr = NULL;

    when_null(data, exit);
    when_null(info, exit);
    when_null(info->obj, exit);

    intf_name = GET_CHAR(amxc_var_get_first(data), "NetDevName");
    ll_addr = GET_CHAR(amxc_var_get_first(data), "Address");
    SAH_TRACEZ_INFO(ME, "intf_path %s: intf_name %s -> %s",
                    info->intf_path, info->intf_name, intf_name);

    if((intf_name == NULL) || (ll_addr == NULL)) {
        // Stop backend if the interface is removed
        SAH_TRACEZ_INFO(ME, "%s stop client on intf %s", info->intf_path, info->intf_name);

        if(info->q_isup != NULL) {
            netmodel_closeQuery(info->q_isup);
            info->q_isup = NULL;
        }
        if(info->ra_info.q_ra_managed_flag != NULL) {
            netmodel_closeQuery(info->ra_info.q_ra_managed_flag);
            info->ra_info.q_ra_managed_flag = NULL;
        }
        if(info->ra_info.q_ra_other_flag != NULL) {
            netmodel_closeQuery(info->ra_info.q_ra_other_flag);
            info->ra_info.q_ra_other_flag = NULL;
        }

        amxp_timer_stop(info->timer_physdown);

        dm_dhcpv6c_start_stop_client(info, false);
        free(info->intf_name);
        info->intf_name = NULL;

    } else {
        // else interface have changed, will be handle by the isup query
        if(info->q_isup == NULL) {
            info->q_isup = netmodel_openQuery_getFirstParameter((const char*) info->intf_path,
                                                                "tr181-dhcpv6client", "NetDevName",
                                                                "ipv6 && netdev-up",
                                                                netmodel_traverse_down,
                                                                client_isup_netmodel_cb, (void*) info);
            if(info->q_isup != NULL) {
                SAH_TRACEZ_INFO(ME, "Successfully added a query to netmodel, for isup %s",
                                info->intf_path);
            } else {
                SAH_TRACEZ_ERROR(ME, "Failed to add a query to netmodel");
            }
        }
        // else the query is already open for the interface

        if(info->ra_info.q_ra_managed_flag == NULL) {
            info->ra_info.q_ra_managed_flag = netmodel_openQuery_getFirstParameter((const char*) info->intf_path,
                                                                                   "tr181-dhcpv6client",
                                                                                   "IPv6Router.Managed", NULL,
                                                                                   netmodel_traverse_down,
                                                                                   client_managed_flag_netmodel_cb, (void*) info);

            if(info->ra_info.q_ra_managed_flag != NULL) {
                SAH_TRACEZ_INFO(ME, "Successfully added a query to netmodel for IPv6Router.Managed %s",
                                info->intf_path);
            } else {
                SAH_TRACEZ_ERROR(ME, "Failed to add a query to netmodel");
            }
        }
        if(info->ra_info.q_ra_other_flag == NULL) {
            info->ra_info.q_ra_other_flag = netmodel_openQuery_getFirstParameter((const char*) info->intf_path,
                                                                                 "tr181-dhcpv6client",
                                                                                 "IPv6Router.Other", NULL,
                                                                                 netmodel_traverse_down,
                                                                                 client_other_flag_netmodel_cb, (void*) info);
            if(info->ra_info.q_ra_other_flag != NULL) {
                SAH_TRACEZ_INFO(ME, "Successfully added a query to netmodel for IPv6Router.Other %s",
                                info->intf_path);
            } else {
                SAH_TRACEZ_ERROR(ME, "Failed to add a query to netmodel");
            }
        }
    }

exit:
    return;
}

static void client_lladdr_netmodel_cb(UNUSED const char* sig_name,
                                      const amxc_var_t* data,
                                      void* priv) {
    client_info_t* info = (client_info_t*) priv;
    const char* ll_addr = NULL;

    when_null(data, exit);
    when_null(info, exit);
    when_null(info->obj, exit);
    ll_addr = amxc_var_constcast(cstring_t, data);
    SAH_TRACEZ_INFO(ME, "intf_path %s: mac addr %s -> %s",
                    info->intf_path, info->ll_addr, ll_addr);

    if(info->ll_addr != NULL) {
        free(info->ll_addr);
        info->ll_addr = NULL;
    }

    if(((ll_addr) == ((void*) 0)) || (*(ll_addr) == 0)) {
        amxd_object_set_value(cstring_t, info->obj, "DUID", "");
    } else {
        info->ll_addr = strdup(ll_addr);
        dm_client_duid_set(info->obj, ll_addr);
    }
exit:
    return;
}

void client_info_clear(client_info_t* info) {
    when_null(info, exit);
    amxp_timer_delete(&(info->timer_physdown));
    if(info->q_name != NULL) {
        dm_dhcpv6c_start_stop_client(info, false);
        netmodel_closeQuery(info->q_name);
    }
    if(info->q_isup != NULL) {
        netmodel_closeQuery(info->q_isup);
    }
    if(info->q_lladdr != NULL) {
        amxd_object_set_value(cstring_t, info->obj, "DUID", "");
        netmodel_closeQuery(info->q_lladdr);
    }
    if(info->ra_info.q_ra_received != NULL) {
        netmodel_closeQuery(info->ra_info.q_ra_received);
    }
    if(info->ra_info.q_ra_managed_flag != NULL) {
        netmodel_closeQuery(info->ra_info.q_ra_managed_flag);
    }
    if(info->ra_info.q_ra_other_flag != NULL) {
        netmodel_closeQuery(info->ra_info.q_ra_other_flag);
    }

    if(info->obj != NULL) {
        info->obj->priv = NULL;
    }
    free(info->intf_name);
    free(info->intf_path);
    free(info->ll_addr);
    free(info);
exit:
    return;
}

static void client_info_update(amxd_object_t* obj, bool enabled) {
    client_info_t* info = NULL;
    when_null(obj, exit);
    when_null_trace(obj->priv, exit, ERROR, "info ptr not set in obj->priv");
    info = (client_info_t*) obj->priv;
    if(enabled == true) {
        info->q_name = netmodel_openQuery_getAddrs((const char*) info->intf_path,
                                                   "tr181-dhcpv6client", "ipv6 && link", netmodel_traverse_down,
                                                   client_intf_netmodel_cb, (void*) info);
        if(info->q_name != NULL) {
            SAH_TRACEZ_INFO(ME, "Successfully added a query to netmodel, for intf %s",
                            info->intf_path);
        } else {
            SAH_TRACEZ_ERROR(ME, "Failed to add a query to netmodel");
        }
    } else {
        amxp_timer_stop(info->timer_physdown);

        dm_dhcpv6c_start_stop_client(info, false);
        if(info->q_name != NULL) {
            netmodel_closeQuery(info->q_name);
            info->q_name = NULL;
        }
        if(info->q_isup != NULL) {
            netmodel_closeQuery(info->q_isup);
            info->q_isup = NULL;
        }
        if(info->ra_info.q_ra_managed_flag != NULL) {
            netmodel_closeQuery(info->ra_info.q_ra_managed_flag);
            info->ra_info.q_ra_managed_flag = NULL;
        }
        if(info->ra_info.q_ra_other_flag != NULL) {
            netmodel_closeQuery(info->ra_info.q_ra_other_flag);
            info->ra_info.q_ra_other_flag = NULL;
        }
        free(info->intf_name);
        info->intf_name = NULL;
    }
exit:
    return;
}

static void dhcpv6c_delay_stop_phys_down(UNUSED amxp_timer_t* local_timer,
                                         void* priv) {
    client_info_t* info = (client_info_t*) priv;
    when_null_trace(info, exit, ERROR, "No private data for delayed shutdown in client");

    dm_dhcpv6c_start_stop_client(info, false);

exit:
    return;
}

static void client_ra_received_netmodel_cb(UNUSED const char* sig_name,
                                           const amxc_var_t* data,
                                           void* priv) {
    client_info_t* info = (client_info_t*) priv;
    bool ra_received = GET_BOOL(data, NULL);

    when_null_trace(info, exit, ERROR, "Private DHCPv6 client info struct is NULL");
    when_null_trace(info->obj, exit, ERROR, "DHCPv6 client object is NULL");

    client_info_update(info->obj, ra_received);

exit:
    return;
}

void open_ra_received_query(client_info_t* info) {
    when_null_trace(info, exit, ERROR, "DHCPv6 client info is NULL");
    when_not_null_trace(info->ra_info.q_ra_received, exit, WARNING, "RA received query was already opened");

    info->ra_info.q_ra_received = netmodel_openQuery_hasFlag((const char*) info->intf_path,
                                                             "tr181-dhcpv6client",
                                                             "iprouter-up", "",
                                                             netmodel_traverse_down,
                                                             client_ra_received_netmodel_cb, (void*) info);
    when_null_trace(info->ra_info.q_ra_received, exit, ERROR, "Failed to add a query to netmodel");

    SAH_TRACEZ_INFO(ME, "Successfully added a query to netmodel, for intf %s", info->intf_path);
exit:
    return;
}

void close_ra_received_query(client_info_t* info) {
    when_null_trace(info, exit, ERROR, "DHCPv6 client info struct is NULL");
    if(info->ra_info.q_ra_received != NULL) {
        netmodel_closeQuery(info->ra_info.q_ra_received);
        info->ra_info.q_ra_received = NULL;
    } else {
        SAH_TRACEZ_WARNING(ME, "RA received query was already closed");
    }
    client_info_update(info->obj, false);
exit:
    return;
}

void client_info_create(amxd_object_t* obj) {
    client_info_t* info = NULL;
    char* intf_path = NULL;
    when_null_trace(obj, exit, ERROR, "Object is NULL");
    when_false_trace(obj->priv == NULL, exit, ERROR, "Failed to subscribe on netmodel," \
                     " priv was not null. For object: %s", obj->name);
    intf_path = amxd_object_get_value(cstring_t, obj, "Interface", NULL);
    if((intf_path == NULL) || (*intf_path == '\0')) {
        SAH_TRACEZ_INFO(ME, "Interface path is empty for DHCPv6.Client.%d", obj->index);
        goto exit;
    }
    info = (client_info_t*) calloc(1, sizeof(client_info_t));
    obj->priv = info;
    info->obj = obj;
    info->ll_addr = NULL;
    info->intf_path = intf_path;
    info->request_addr = amxd_object_get_value(bool, obj, "RequestAddresses", NULL);
    info->request_pref = amxd_object_get_value(bool, obj, "RequestPrefixes", NULL);
    amxp_timer_new(&(info->timer_physdown), dhcpv6c_delay_stop_phys_down, info);

    if(amxd_object_get_value(bool, obj, "Enable", NULL) == true) {
        open_ra_received_query(info);
    }
    info->q_lladdr = netmodel_openQuery_getFirstParameter((const char*) intf_path,
                                                          "tr181-dhcpv6client",
                                                          "MACAddress", "",
                                                          netmodel_traverse_down,
                                                          client_lladdr_netmodel_cb, (void*) info);
    if(info->q_lladdr != NULL) {
        SAH_TRACEZ_INFO(ME, "Successfully added a query to netmodel, for intf %s", info->intf_path);
    } else {
        SAH_TRACEZ_ERROR(ME, "Failed to add a query to netmodel");
    }
exit:
    return;
}