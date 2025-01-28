%populate {
{% if (BDfn.hasAnyUpstream()) : %}
    object DHCPv6Client {
        object 'Client' {
            instance add('wan') {
                parameter 'Enable' = true;
                parameter 'Interface' = "${ip_intf_wan}";
                parameter 'RequestAddresses' = false;
                parameter 'RequestPrefixes' = true;
                object 'SentOption' {
                    instance add('cpe-SentOption-1') {
                        parameter 'Enable' = true;
                        parameter 'Tag' = 17;
                        parameter 'Value' = "$(AP_DHCPV6_OPTION_17_VALUE)";
                    }
                }
            }
        }
    }
{% endif; %}
}
