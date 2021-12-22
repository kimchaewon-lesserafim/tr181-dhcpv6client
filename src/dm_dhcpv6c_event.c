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
#include "dm_client.h"
#include "firewall.h"

void _dhcpv6c_enable_changed(UNUSED const char* const event_name,
                             const amxc_var_t* const event_data,
                             UNUSED void* const priv) {
    const char* datapath = NULL;
    char* interface = NULL;
    amxd_object_t* dm_client = NULL;
    bool client_is_enabled = GETP_BOOL(event_data, "parameters.Enable.to");

    datapath = GETP_CHAR(event_data, "path");
    SAH_TRACEZ_INFO(ME, "<%s> enabled: %s", datapath,
                    (client_is_enabled ? "true" : "false"));

    dm_client = amxd_dm_findf(dhcpv6c_get_dm(), "%s", datapath);
    SAH_TRACEZ_INFO(ME, "select object %s", (dm_client == NULL) ? "not ok" : "ok");
    when_null(dm_client, exit);
    interface = amxd_object_get_value(cstring_t, dm_client, "Interface", NULL);
    /*
       enabled = true, enable UDP port (Firewall), then start client
       enabled = false and
       Status = Enabled -> stop client ->
                           stopped or unbound action disables UDP port
       Status = Error_misconfigured -> reset Status to Disable
     */
    if(client_is_enabled) {
        firewall_open_dhcp_port(interface);
        dm_dhcpv6c_start_stop_client(dm_client, interface, true);
    } else {
        char* status = amxd_object_get_value(cstring_t, dm_client, "Status", NULL);
        if(strcmp(status, "Enabled") == 0) {
            dm_dhcpv6c_start_stop_client(dm_client, interface, false);
        } else {
            dm_client_status(dm_client, dhcpv6c_status_disabled);
        }
        free(status);
    }
    free(interface);
exit:
    return;
}
