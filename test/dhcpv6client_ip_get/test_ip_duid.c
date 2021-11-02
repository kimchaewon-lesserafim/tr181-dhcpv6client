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
#include <stdlib.h>
#include <stdio.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>

#include <amxo/amxo.h>

#include "../common/mock.h"
#include "../common/common_functions.h"

#include "dhcpv6client.h"
#include "dm_ip_get.h"
#include "test_ip_duid.h"


extern int duid_get(amxc_string_t* str_duid,
                    const char* if_name);

#define UNUSED __attribute__((unused))

#define DHCPV6_TEST "../common/dhcpv6client_test.odl"
#define DUMMY_TEST_ODL "../common/dummy.odl"

static amxd_dm_t dm;
static amxo_parser_t parser;
static amxb_bus_ctx_t* bus_ctx = NULL;

static char* ex_func_name = NULL;
int __wrap_amxm_execute_function(UNUSED const char* const shared_object_name,
                                 UNUSED const char* const module_name,
                                 UNUSED const char* const func_name,
                                 UNUSED amxc_var_t* args,
                                 UNUSED amxc_var_t* ret);

int __wrap_amxm_so_open(amxm_shared_object_t** so,
                        const char* shared_object_name,
                        const char* const path_to_so);

int __wrap_amxm_execute_function(UNUSED const char* const shared_object_name,
                                 const char* const module_name,
                                 UNUSED const char* const func_name,
                                 UNUSED amxc_var_t* args,
                                 UNUSED amxc_var_t* ret) {
    const char* exp_mod_name = "mod-odhcp6c";

    printf("mocking amxm_execute_function: %s %s %s\n",
           shared_object_name, module_name, func_name);
    assert_string_equal(exp_mod_name, module_name);
    when_null(ex_func_name, exit);
    assert_string_equal(ex_func_name, func_name);

exit:
    return 0;
}

int __wrap_amxm_so_open(UNUSED amxm_shared_object_t** so,
                        const char* shared_object_name,
                        const char* const path_to_so) {
    printf("mocking amxm_so_open: %s %s\n", shared_object_name, path_to_so);
    return 0;
}

static void handle_events(void) {
    printf("Handling events ");
    while(amxp_signal_read() == 0) {
        printf(".");
    }
    printf("\n");
}

int test_setup(UNUSED void** state) {
    amxd_object_t* root_obj = NULL;

    assert_int_equal(amxd_dm_init(&dm), amxd_status_ok);
    assert_int_equal(amxo_parser_init(&parser), 0);
    assert_int_equal(test_register_dummy_be(), 0);

    amxo_resolver_ftab_add(&parser, "setService", AMXO_FUNC(dummy_function_get));
    amxo_resolver_ftab_add(&parser, "deleteService", AMXO_FUNC(dummy_function_get));

    root_obj = amxd_dm_get_root(&dm);
    assert_non_null(root_obj);

    resolver_add_all_functions(&parser);

    assert_int_equal(amxo_parser_parse_file(&parser, DHCPV6_TEST, root_obj), 0);
    assert_int_equal(amxo_parser_parse_file(&parser, DUMMY_TEST_ODL, root_obj), 0);

    // Create dummy/fake bus connections
    assert_int_equal(amxb_connect(&bus_ctx, "dummy:/tmp/dummy.sock"), 0);
    amxo_connection_add(&parser, amxb_get_fd(bus_ctx), connection_read, "dummy:/tmp/dummy.sock", AMXO_BUS, bus_ctx);
    // Register data model
    amxb_register(bus_ctx, &dm);

    _dummy_main(0, &dm, &parser);

    dummy_set_file("Firewall_setService", "../common/data/retval_0.json", NULL);
    dummy_set_file("Firewall_deleteService", "../common/data/retval_0.json", NULL);

    handle_events();
    return 0;
}

int test_teardown(UNUSED void** state) {
    _dummy_main(1, &dm, &parser);

    amxo_resolver_import_close_all();
    amxo_parser_clean(&parser);
    amxd_dm_clean(&dm);

    test_unregister_dummy_be();

    return 0;
}

void test_get_ip(UNUSED void** state) {
    char* ifname = NULL;
    char* name = NULL;

    assert_int_equal(_dhcpv6client_main(0, &dm, &parser), 0);
    handle_events();

    ifname = dm_ip_get_ifname("IP.Interface.1.");
    assert_string_equal(ifname, "lo");
    free(ifname);
    ifname = dm_ip_get_ifname("IP.Interface.notexisting.");
    assert_null(ifname);
    free(ifname);
    ifname = dm_ip_get_ifname("");
    assert_null(ifname);
    free(ifname);
    ifname = dm_ip_get_ifname(NULL);
    assert_null(ifname);
    free(ifname);

    name = dm_ip_get_interface_path("eth0");
    assert_string_equal(name, "IP.Interface.2.");
    free(name);
    name = dm_ip_get_interface_path("unknown");
    assert_null(name);
    free(name);
    name = dm_ip_get_interface_path("");
    assert_null(name);
    free(name);
    name = dm_ip_get_interface_path(NULL);
    assert_null(name);
    free(name);
}

void test_duid(UNUSED void** state) {
    amxc_string_t duid;
    amxc_string_init(&duid, 0);

    assert_int_equal(duid_get(&duid, ""), -1);
    assert_int_equal(duid_get(&duid, NULL), -1);
    assert_int_equal(duid_get(NULL, "IP.Interface.2."), -1);
    assert_int_equal(duid_get(&duid, "IP.Interface.2."), 0);
    assert_int_equal(strncmp(amxc_string_get(&duid, 0), "00030001", 8), 0);
    assert_int_equal(_dhcpv6client_main(1, &dm, &parser), 0);

    amxc_string_clean(&duid);
}
