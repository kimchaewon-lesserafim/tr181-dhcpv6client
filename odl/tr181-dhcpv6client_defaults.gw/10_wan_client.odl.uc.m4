%config {
    vendor_class_dslforum_org = "00000DE9000C64736C666F72756D2E6F7267";
}

%populate {
{% if (BDfn.hasAnyUpstream()) : %}
    object DHCPv6Client {
        object 'Client' {
            instance add('wan') {
                parameter 'Enable' = true;
                parameter 'Interface' = "${ip_intf_wan}";
                parameter 'RequestAddresses' = false;
                parameter 'RequestPrefixes' = true;

m4_ifelse(CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_TR069_DISCOVERY_ENABLED,`y', `
                // option 17 is preppended to a default list of requested options ("23,31,32,64,65")
                // see dhcpv6c_definition.odl
                parameter "RequestedOptions" = "17,23,31,32,64,65";
')
                object 'SentOption' {
m4_ifelse(CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_TR069_DISCOVERY_ENABLED,`y', `
                    instance add("sent-option-16") {
                        parameter "Enable" = true;
                        parameter "Tag" = 16; // vendor-class option
                        parameter "Alias" = "sent-option-16";
                        parameter "Value" = "${vendor_class_dslforum_org}";
                    }
')
                }
            }
        }
    }
{% endif; %}
}
