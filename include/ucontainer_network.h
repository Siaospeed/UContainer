#ifndef UCONTAINER_NETWORK_H_
#define UCONTAINER_NETWORK_H_


#include <string>

#include "ucontainer_config.h"
#include "ucontainer_process.h"
#include "utils.h"

class UContainerNetwork {
public:
    explicit UContainerNetwork(pid_t child_pid, const UContainerConfig& config)
        : child_pid_(child_pid), config_(config) {}

    ~UContainerNetwork() {
        const std::string& ipv4_subnet = config_.ipv4_subnet_cidr;
        const std::string& ipv6_subnet = config_.ipv6_subnet_cidr;

        std::string del_v4_rules;
        del_v4_rules.append("iptables -t nat -D POSTROUTING -s ")
                    .append(ipv4_subnet).append(" ! -d ").append(ipv4_subnet)
                    .append(" -j MASQUERADE 2>/dev/null");
        utils::RunCommand(del_v4_rules);

        std::string del_v6_rules;
        del_v6_rules.append("ip6tables -t nat -D POSTROUTING -s ")
                    .append(ipv6_subnet).append(" ! -d ").append(ipv6_subnet)
                    .append(" -j MASQUERADE 2>/dev/null");
        utils::RunCommand(del_v6_rules);

        std::string del_veth;
        del_veth.append("ip link del ").append(veth0_).append(" 2>/dev/null");
        utils::RunCommand(del_veth);
    }

    bool SetupNetwork();

private:
    pid_t child_pid_;
    const UContainerConfig& config_;

    std::string ipv4_prefix_length_ = "0";
    std::string ipv6_prefix_length_ = "0";

    std::string veth0_ = "vethuc0_" + config_.container_id;
    std::string veth1_ = "vethuc1_" + config_.container_id;

    bool SetupIptables();
    bool SetupVeth();
};

#endif // !UCONTAINER_NETWORK_H_
