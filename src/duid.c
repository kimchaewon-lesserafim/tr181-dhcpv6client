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
#include <string.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <net/if.h>
#include <net/if_arp.h>

#include "dhcpv6client.h"
#include "dm_ip_get.h"

int duid_get(amxc_string_t* str_duid,
             const char* name);

int duid_get(amxc_string_t* str_duid,
             const char* name) {
    int retval = -1;
    uint8_t duid[10];
    int fd = -1;
    struct ifreq ifr;
    size_t if_name_len = 0;
    // Lookup IP.Interface.x to interface name
    char* if_name = dm_ip_get_ifname(name);
    when_null_trace(str_duid, exit, ERROR, "string parameter missing");
    when_str_empty_trace(if_name, exit, ERROR, "%s to ifname lookup", name);
    if_name_len = strlen(if_name);
    when_failed_trace((if_name_len >= sizeof(ifr.ifr_name)), exit, ERROR,
                      "interface name \'%s\' is too long", if_name);
    strcpy(ifr.ifr_name, if_name);

    fd = socket(AF_UNIX, SOCK_DGRAM, 0);
    when_failed_trace((fd == -1), exit, ERROR, "Get socket error: %s",
                      strerror(errno));

    if(ioctl(fd, SIOCGIFHWADDR, &ifr) == -1) {
        int temp_errno = errno;
        close(fd);
        SAH_TRACEZ_ERROR(ME, "%s", strerror(temp_errno));
        goto exit;
    }
    close(fd);

    when_failed_trace((ifr.ifr_hwaddr.sa_family != ARPHRD_ETHER), exit, ERROR,
                      "not an Ethernet interface \'%s\'", if_name);
    // Set duid type to DUID-LL
    duid[0] = 0;
    duid[1] = 3;
    // Specify Ethernet hardware type
    duid[2] = 0;
    duid[3] = 1;
    // Copy MAC address of this interface
    memcpy(&duid[4], ifr.ifr_hwaddr.sa_data, 6);
    amxc_string_bytes_2_hex_binary(str_duid, (const char*) duid, 10, NULL);
    retval = 0;
exit:
    free(if_name);
    return retval;
}