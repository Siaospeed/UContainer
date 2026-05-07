#ifndef UCONTAINER_UCONTAINER_CONFIG_H_
#define UCONTAINER_UCONTAINER_CONFIG_H_

#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct UContainerConfig {
    std::string container_id;
    std::string container_image = "alpine-3.19";
    std::vector<std::string> command = {"/bin/sh"};

    size_t memory_limit_bytes = 256 * 1024 * 1024;
    size_t stack_size = 8 * 1024 * 1024;

    std::string ipv4_subnet_cidr = "10.85.86.0/24";
    std::string ipv4_gateway = "10.85.86.1";
    std::string ipv4_container = "10.85.86.2";

    std::string ipv6_subnet_cidr = "fc00:8586::/64";
    std::string ipv6_gateway = "fc00:8586::1";
    std::string ipv6_container = "fc00:8586::2";

    bool force_reset = false;

    static constexpr std::string_view alpine_download_url =
        "https://dl-cdn.alpinelinux.org/alpine/v3.19/releases/x86_64/alpine-minirootfs-3.19.1-x86_64.tar.gz";

    enum class State {
        RUN,
        FORCE_RESET,
        FAILED
    } state;
};

std::optional<UContainerConfig> ParseArgs(int argc, char* argv[]);

#endif // !UCONTAINER_UCONTAINER_CONFIG_H_
