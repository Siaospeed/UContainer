#include "ucontainer_network.h"

#include <iostream>
#include <string>

#include "utils.h"

bool UContainerNetwork::SetupNetwork() {
    if (utils::IsValidIp(config_.ipv4_gateway) != IpType::IPV4 ||
        utils::IsValidIp(config_.ipv4_container) != IpType::IPV4 ||
        utils::IsValidIp(config_.ipv6_gateway) != IpType::IPV6 ||
        utils::IsValidIp(config_.ipv6_container) != IpType::IPV6) {
        LOG_ERROR("Invalid IP address");
        return false;
    }

    if (utils::IsValidCidr(config_.ipv4_subnet_cidr) != CidrType::IPV4 ||
        utils::IsValidCidr(config_.ipv6_subnet_cidr) != CidrType::IPV6) {
        LOG_ERROR("Invalid subnet CIDR");
        return false;
    }

    ipv4_prefix_length_ = config_.ipv4_subnet_cidr.substr(config_.ipv4_subnet_cidr.find('/') + 1);
    ipv6_prefix_length_ = config_.ipv6_subnet_cidr.substr(config_.ipv6_subnet_cidr.find('/') + 1);

    if (!SetupVeth() || !SetupIptables()) {
        LOG_ERROR("Failed to setup container network");
        return false;
    }

    return true;
}

bool UContainerNetwork::SetupVeth() {
    const std::string& ipv4_gateway = config_.ipv4_gateway;
    const std::string& ipv6_gateway = config_.ipv6_gateway;
    const std::string& ipv4_container = config_.ipv4_container;
    const std::string& ipv6_container = config_.ipv6_container;

    std::string pid_str = std::to_string(child_pid_);

    std::string ns_exec = "nsenter -t " + pid_str + " -n ";
    std::string cmd;

    // Create veths
    cmd = "ip link add " + veth0_ + " type veth peer name " + veth1_;
    if (!utils::RunCommand(cmd)) LOG_ERROR("Failed to add veth pair");

    // Move veth1 to namespace (container)
    cmd = "ip link set " + veth1_ + " netns " + pid_str;
    if (!utils::RunCommand(cmd)) LOG_ERROR("Failed to move veth to container");

    // Change the name of veth1, make it readable
    cmd = ns_exec + "ip link set " + veth1_ + " name eth0";
    if (!utils::RunCommand(cmd)) LOG_WARN("Failed to change the name of veth in container");
    else veth1_ = "eth0";

    // Activate interfaces before routing
    cmd = "ip link set " + veth0_ + " up"; // host veth0
    if (!utils::RunCommand(cmd)) LOG_ERROR("Failed to activate host veth");

    cmd = ns_exec + "ip link set lo up"; // container lo
    if (!utils::RunCommand(cmd)) LOG_ERROR("Failed to activate container lo");

    cmd = ns_exec + "ip link set " + veth1_ + " up"; // container veth1
    if (!utils::RunCommand(cmd)) LOG_ERROR("Failed to activate container veth");

    // Add IP address
    cmd = "ip addr add " + ipv4_gateway + '/' + ipv4_prefix_length_ + " dev " + veth0_; // host IPv4
    if (!utils::RunCommand(cmd)) LOG_ERROR("Failed to config IPv4 address");
    cmd = "ip -6 addr add " + ipv6_gateway + '/' + ipv6_prefix_length_ + " dev " + veth0_; // host IPv6
    if (!utils::RunCommand(cmd)) LOG_ERROR("Failed to config IPv6 address");

    cmd = ns_exec + "ip addr add " + ipv4_container + '/' + ipv4_prefix_length_ + " dev " + veth1_; // container IPv4
    std::system(cmd.c_str());
    cmd = ns_exec + "ip -6 addr add "+ ipv6_container + '/' + ipv6_prefix_length_ + " dev " + veth1_; // container IPv6
    std::system(cmd.c_str());

    // Add default route
    cmd = ns_exec + "ip route add default via " + ipv4_gateway;
    if (std::system(cmd.c_str())) {
        LOG_WARN("Failed to add default route");
        return false;
    }
    cmd = ns_exec + "ip -6 route add default via " + ipv6_gateway;
    if (std::system(cmd.c_str())) {
        LOG_WARN("Failed to add IPv6 default route");
    }

    return true;
}

bool UContainerNetwork::SetupIptables() {
    const std::string& ipv4_subnet = config_.ipv4_subnet_cidr;
    const std::string& ipv6_subnet = config_.ipv6_subnet_cidr;

    // Enable host IP forwarding
    if (!utils::RunCommand("sysctl -w net.ipv4.ip_forward=1 > /dev/null 2>&1")) {
        LOG_ERROR("Failed to enable host IPv4 forwarding");
        return false;
    }

    if (!utils::RunCommand("sysctl -w net.ipv6.conf.all.forwarding=1 > /dev/null 2>&1")) {
        LOG_ERROR("Failed to enable host IPv6 forwarding");
        return false;
    }

    // Add IPv4 NAT rules
    std::string add_v4_rule;
    add_v4_rule.append("iptables -t nat -A POSTROUTING -s ").append(ipv4_subnet)
               .append(" ! -d ").append(ipv4_subnet)
               .append(" -j MASQUERADE");
    if (!utils::RunCommand(add_v4_rule)) {
        LOG_ERROR("Failed to setup IPv4 NAT");
        return false;
    }

    // Add IPv6 rules
    std::string add_v6_rule;
    add_v6_rule.append("ip6tables -t nat -A POSTROUTING -s ").append(ipv6_subnet)
               .append(" ! -d ").append(ipv6_subnet)
               .append(" -j MASQUERADE");
    if (!utils::RunCommand(add_v6_rule)) {
        LOG_ERROR("Failed to setup IPv6 NAT");
        return false;
    }

    return true;
}
