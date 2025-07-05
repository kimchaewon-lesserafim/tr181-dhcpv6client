%populate {
{% if (!BDfn.hasAnyUpstream()) : %}
    object DHCPv6Client {
        object 'Client' {
{% for (let Bridge in BD.Bridges) : %}
            instance add('{{lc(Bridge)}}') {
                parameter 'Enable' = true;
                parameter 'Interface' = "${ip_intf_{{lc(Bridge)}}}";
                parameter 'RequestAddresses' = false;
                parameter 'RequestPrefixes' = false;
{% if ( lc(Bridge) == "lan" ) : %}
                object 'SentOption' {
                    instance add('cpe-SentOption-1') {
                        parameter 'Enable' = true;
                        parameter 'Tag' = 17;
                        parameter 'Value' = "$(AP_DHCPV6_OPTION_17_VALUE)";
                    }
                }
{% endif; %}
            }
{% endfor; %}
        }
    }
{% endif; %}
}
