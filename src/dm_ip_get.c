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

#include "dm_ip_get.h"

char* dm_ip_get_interface_path(const char* ifname) {
    amxc_var_t ret;
    amxc_string_t path;
    amxb_bus_ctx_t* ctx = amxb_be_who_has("IP.");
    const char* interface = NULL;
    char* result = NULL;

    when_str_empty(ifname, exit);
    amxc_var_init(&ret);
    amxc_string_init(&path, 0);
    amxc_string_setf(&path, "IP.Interface.[Name=='%s'].", ifname);
    amxb_get(ctx, amxc_string_get(&path, 0), 0, &ret, 3);
    interface = amxc_var_key(amxc_var_get_first(GET_ARG(&ret, "0")));
    if(interface != NULL) {
        result = strdup(interface);
    }

    amxc_var_clean(&ret);
    amxc_string_clean(&path);
exit:
    return result;
}

char* dm_ip_get_ifname(const char* interface) {
    amxc_var_t ret;
    amxb_bus_ctx_t* ctx = amxb_be_who_has("IP.");
    const char* ifname = NULL;
    char* result = NULL;

    when_str_empty(interface, exit);
    amxc_var_init(&ret);
    amxb_get(ctx, interface, 0, &ret, 3);
    ifname = GET_CHAR(amxc_var_get_first(GET_ARG(&ret, "0")), "Name");
    if(ifname != NULL) {
        result = strdup(ifname);
    }

    amxc_var_clean(&ret);
exit:
    return result;
}
