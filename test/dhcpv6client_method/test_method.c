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
#include <string.h>
#include <setjmp.h>
#include <stdarg.h>
#include <cmocka.h>

#include <amxc/amxc.h>
#include <amxp/amxp.h>

#include <amxd/amxd_dm.h>
#include <amxd/amxd_object.h>
#include <amxd/amxd_transaction.h>

#include <amxo/amxo.h>

#include <amxut/amxut_bus.h>
#include <amxut/amxut_dm.h>

#include "../common/mock.h"
#include "../common/common_functions.h"

#include "dhcpv6client.h"
#include "dm_client.h"
#include "dm_dhcpv6client.h"
#include "test_method.h"

#define UNUSED __attribute__((unused))

#define DHCPV6_TEST "../common/dhcpv6client_test.odl"
#define DUMMY_TEST_ODL "../common/dummy.odl"

static amxo_parser_t parser;
static amxb_bus_ctx_t* bus_ctx = NULL;

static char* exp_func_name = NULL;
int __wrap_amxm_execute_function(const char* const shared_object_name,
                                 const char* const module_name,
                                 const char* const func_name,
                                 amxc_var_t* args,
                                 amxc_var_t* ret);

int __wrap_amxm_so_open(amxm_shared_object_t** so,
                        const char* shared_object_name,
                        const char* const path_to_so);

int __wrap_amxm_execute_function(const char* const shared_object_name,
                                 const char* const module_name,
                                 const char* const func_name,
                                 amxc_var_t* args,
                                 UNUSED amxc_var_t* ret) {
    bool firewall = strcmp(shared_object_name, "fw") == 0;
    const char* exp_mod_name = firewall ? "fw" : "mod-odhcp6c";
    const char* exp_obj_name = firewall ? "fw" : "mod-odhcp6c";
    char* str_args = amxc_var_dyncast(cstring_t, args);

    assert_string_equal(exp_obj_name, shared_object_name);
    assert_string_equal(exp_mod_name, module_name);
    when_null(exp_func_name, exit);
    assert_string_equal(exp_func_name, func_name);
    if(strcmp(func_name, "renew-dhcpv6c") == 0) {
        const char* exp_args = "Client:DHCPv6Client.Client.1";
        assert_string_equal(exp_args, str_args);
    } else if(strcmp(func_name, "release-dhcpv6c") == 0) {
        const char* exp_args = "Client:DHCPv6Client.Client.1";
        assert_string_equal(exp_args, str_args);
    } else if(strcmp(func_name, "start-dhcpv6c") == 0) {
        const char* exp_args = "SentOption:Tag:61,Value:00020001,ifname:eth0," \
            "Client:DHCPv6Client.Client.1,RequestedOptions:23,31";
        assert_string_equal(exp_args, str_args);
    } else if(strcmp(func_name, "stop-dhcpv6c") == 0) {
        const char* exp_args = "ifname:eth0,Client:DHCPv6Client.Client.1";
        assert_string_equal(exp_args, str_args);
    } else if(strcmp(func_name, "odhcp6c-script") == 0) {
        const char* exp_args = "action:started";
        if(strcmp(str_args, exp_args) == 0) {
            amxc_var_set(int32_t, ret, 0);
        } else {
            amxc_var_set(int32_t, ret, -1);
        }
    } else if(strcmp(func_name, "set_service")) {
        if(firewall) {
            amxc_var_set(int32_t, ret, 0);
        } else {
            amxc_var_set(int32_t, ret, -1);
        }
    } else if(strcmp(func_name, "delete_service")) {
        if(firewall) {
            amxc_var_set(int32_t, ret, 0);
        } else {
            amxc_var_set(int32_t, ret, -1);
        }
    } else {
        printf("mocking amxm_execute_function: %s %s\n",
               module_name, func_name);
        printf("args: '%s'\n", str_args);
        fflush(stdout);
        amxc_var_dump(args, STDOUT_FILENO);
        // Assert here
        assert_string_equal(func_name, " unknown-function ");
    }
exit:
    free(str_args);
    return 0;
}

int __wrap_amxm_so_open(UNUSED amxm_shared_object_t** so,
                        UNUSED const char* shared_object_name,
                        UNUSED const char* const path_to_so) {
    return 0;
}

int test_setup(UNUSED void** state) {
    amxo_parser_t* parser = NULL;

    amxut_bus_setup(state);

    parser = amxut_bus_parser();

    amxo_resolver_ftab_add(parser, "setService", AMXO_FUNC(dummy_function_get));
    amxo_resolver_ftab_add(parser, "deleteService", AMXO_FUNC(dummy_function_get));

    resolver_add_all_functions(parser);

    amxut_dm_load_odl(DHCPV6_TEST);
    amxut_dm_load_odl(DUMMY_TEST_ODL);

    exp_func_name = NULL;
    assert_int_equal(_dhcpv6client_main(AMXO_START, amxut_bus_dm(), parser), 0);
    amxut_bus_handle_events();
    return 0;
}

int test_teardown(void** state) {
    exp_func_name = NULL;
    assert_int_equal(_dhcpv6client_main(AMXO_STOP, amxut_bus_dm(), amxut_bus_parser()), 0);
    amxut_bus_handle_events();
    amxut_bus_teardown(state);
    return 0;
}

void test_method_client_action(UNUSED void** state) {
    const char* prefix = GET_CHAR(dhcpv6c_get_config(), "global_vendor_prefix_");
    amxc_var_t args;
    amxc_var_t ret;
    amxc_string_t status_param;

    amxc_var_init(&args);
    amxc_var_init(&ret);
    amxc_string_init(&status_param, 0);
    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &args, "Client", "DHCPv6Client.Client.1");
    amxc_var_add_key(uint32_t, &args, "Action", DHCPV6_ACTION_STARTED);
    amxc_string_setf(&status_param, "%sDHCPv6Status", prefix);

    assert_int_equal(dm_client_action("dm_client_action", &args, &ret), 0);
    assert_int_equal(GET_INT32(&ret, NULL), 0);
    amxut_bus_handle_events();
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", amxc_string_get(&status_param, 0), "Started");
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", "Status", "Error_Misconfigured");

    amxc_var_clean(&ret);
    amxc_var_init(&ret);

    amxc_var_set(uint32_t, amxc_var_get_key(&args, "Action", AMXC_VAR_FLAG_DEFAULT), DHCPV6_ACTION_INFORMED);
    assert_int_equal(dm_client_action("dm_client_action", &args, &ret), 0);
    assert_int_equal(GET_INT32(&ret, NULL), 0);
    amxut_bus_handle_events();
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", amxc_string_get(&status_param, 0), "Informed");

    amxc_var_clean(&ret);
    amxc_var_init(&ret);

    amxc_var_set(uint32_t, amxc_var_get_key(&args, "Action", AMXC_VAR_FLAG_DEFAULT), DHCPV6_ACTION_BOUND);
    assert_int_equal(dm_client_action("dm_client_action", &args, &ret), 0);
    assert_int_equal(GET_INT32(&ret, NULL), 0);
    amxut_bus_handle_events();
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", amxc_string_get(&status_param, 0), "Bound");

    amxc_var_clean(&ret);
    amxc_var_init(&ret);

    amxc_var_set(uint32_t, amxc_var_get_key(&args, "Action", AMXC_VAR_FLAG_DEFAULT), DHCPV6_ACTION_REBOUND);
    assert_int_equal(dm_client_action("dm_client_action", &args, &ret), 0);
    assert_int_equal(GET_INT32(&ret, NULL), 0);
    amxut_bus_handle_events();
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", amxc_string_get(&status_param, 0), "Rebound");

    amxc_var_clean(&ret);
    amxc_var_init(&ret);

    amxc_var_set(uint32_t, amxc_var_get_key(&args, "Action", AMXC_VAR_FLAG_DEFAULT), DHCPV6_ACTION_RENEWED);
    assert_int_equal(dm_client_action("dm_client_action", &args, &ret), 0);
    assert_int_equal(GET_INT32(&ret, NULL), 0);
    amxut_bus_handle_events();
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", amxc_string_get(&status_param, 0), "Renewed");

    amxc_var_clean(&ret);
    amxc_var_init(&ret);

    amxc_var_set(uint32_t, amxc_var_get_key(&args, "Action", AMXC_VAR_FLAG_DEFAULT), DHCPV6_ACTION_RECONFIGURED);
    assert_int_equal(dm_client_action("dm_client_action", &args, &ret), 0);
    assert_int_equal(GET_INT32(&ret, NULL), 0);
    amxut_bus_handle_events();
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", amxc_string_get(&status_param, 0), "Reconfigured");

    amxc_var_clean(&ret);
    amxc_var_init(&ret);

    amxc_var_set(uint32_t, amxc_var_get_key(&args, "Action", AMXC_VAR_FLAG_DEFAULT), DHCPV6_ACTION_UNBOUND);
    assert_int_equal(dm_client_action("dm_client_action", &args, &ret), 0);
    assert_int_equal(GET_INT32(&ret, NULL), 0);
    amxut_bus_handle_events();
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", amxc_string_get(&status_param, 0), "Unbound");

    amxc_var_clean(&ret);
    amxc_var_init(&ret);

    amxc_var_set(uint32_t, amxc_var_get_key(&args, "Action", AMXC_VAR_FLAG_DEFAULT), DHCPV6_ACTION_STOPPED);
    assert_int_equal(dm_client_action("dm_client_action", &args, &ret), 0);
    assert_int_equal(GET_INT32(&ret, NULL), 0);
    amxut_bus_handle_events();
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", amxc_string_get(&status_param, 0), "Stopped");
    amxut_dm_param_equals(cstring_t, "DHCPv6Client.Client.1", "Status", "Error_Misconfigured");

    amxc_var_clean(&args);
    amxc_var_clean(&ret);

    amxc_var_init(&args);
    amxc_var_init(&ret);
    amxc_var_set_type(&args, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &args, "Client", "DHCPv6Client.Client.0");
    amxc_var_add_key(uint32_t, &args, "Action", DHCPV6_ACTION_STARTED);

    assert_int_equal(dm_client_action("dm_client_action", &args, &ret), -1);
    assert_int_equal(GET_INT32(&ret, NULL), -1);

    amxc_var_clean(&args);
    amxc_var_clean(&ret);
    amxc_string_clean(&status_param);
}

void test_method_client_renew(UNUSED void** state) {
    amxd_object_t* client = amxd_dm_findf(amxut_bus_dm(), "DHCPv6Client.Client.1.");
    client_info_t* info = NULL;
    amxc_var_t retval;
    amxc_var_t args;

    assert_non_null(client);
    info = (client_info_t*) client->priv;
    assert_non_null(info);

    amxc_var_init(&args);
    amxc_var_init(&retval);

    // Client not started
    info->flags.bit.client_started = false;
    assert_int_equal(_Renew(client, NULL, &args, &retval), amxd_status_unknown_error);

    // Client started
    info->flags.bit.client_started = true;
    exp_func_name = "renew-dhcpv6c";
    assert_int_equal(_Renew(client, NULL, &args, &retval), amxd_status_ok);

    amxc_var_clean(&args);
    amxc_var_clean(&retval);
}

void test_method_client_release(UNUSED void** state) {
    amxd_object_t* client = amxd_dm_findf(amxut_bus_dm(), "DHCPv6Client.Client.1.");
    client_info_t* info = NULL;
    amxc_var_t retval;
    amxc_var_t args;

    assert_non_null(client);
    info = (client_info_t*) client->priv;
    assert_non_null(info);

    amxc_var_init(&args);
    amxc_var_init(&retval);

    // Client not started
    info->flags.bit.client_started = false;
    assert_int_equal(_Release(client, NULL, &args, &retval), amxd_status_unknown_error);

    // Client started
    info->flags.bit.client_started = true;
    exp_func_name = "release-dhcpv6c";
    assert_int_equal(_Release(client, NULL, &args, &retval), amxd_status_ok);


    amxc_var_clean(&args);
    amxc_var_clean(&retval);
}