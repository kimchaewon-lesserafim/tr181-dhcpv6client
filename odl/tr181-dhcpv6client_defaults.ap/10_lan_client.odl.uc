%populate {
    object DHCPv6Client {
        object 'Client' {
            instance add('wan') {
                parameter 'Enable' = true;
                parameter 'Interface' = "${ip_intf_wan}";
                parameter 'RequestAddresses' = true;
                parameter 'RequestPrefixes' = false;
            }
        }
    }
}
