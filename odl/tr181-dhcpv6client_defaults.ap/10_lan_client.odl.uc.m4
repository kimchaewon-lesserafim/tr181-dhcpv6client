%config {
    vendor_class_dslforum_org_usp = "00000DE9001064736C666F72756D2E6F72675F757370";
    vendor_class_usp = "00000DE90003757370";
    vendor_class_dslforum_org = "00000DE9000C64736C666F72756D2E6F7267";
}

%populate {
    object DHCPv6Client {
        object 'Client' {
            instance add('lan') {
                parameter 'Enable' = true;
                parameter 'Interface' = "${ip_intf_lan}";
                parameter 'RequestAddresses' = true;
                parameter 'RequestPrefixes' = false;
m4_ifdef(`REQUEST_OPTION_17', `
                // option 17 is preppended to a default list of requested options ("23,31,32,64,65")
                // see dhcpv6c_definition.odl
                parameter "RequestedOptions" = "17,23,31,32,64,65";
')
                object 'SentOption' {
m4_ifdef(`CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_SENTOPTION_17', `
                    instance add("sent-option-17") {
                        parameter "Enable" = true;
                        parameter "Tag" = 17; // vendor-specific information option
                        parameter "Alias" = "sent-option-17";
                        parameter "Value" = "CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_SENTOPTION_17";
                    }
')
m4_ifelse(CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_USP_DISCOVERY_ENABLED`'CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_TR069_DISCOVERY_ENABLED,`',`',`
                    instance add("sent-option-16") {
                        parameter "Enable" = true;
                        parameter "Tag" = 16; // vendor-class option
                        parameter "Alias" = "sent-option-16";
    m4_ifelse(CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_USP_DISCOVERY_ENABLED`'CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_TR069_DISCOVERY_ENABLED,`yy',`
                        parameter "Value" = "${vendor_class_dslforum_org_usp}";
    ',`
        m4_ifelse(CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_USP_DISCOVERY_ENABLED,`y',`
                        parameter "Value" = "${vendor_class_usp}";
        ')
        m4_ifelse(CONFIG_SAH_AMX_TR181_DHCPV6CLIENT_TR069_DISCOVERY_ENABLED,`y',`
                        parameter "Value" = "${vendor_class_dslforum_org}";
        ')
    ')              }
')
                }
            }
        }
    }
}
