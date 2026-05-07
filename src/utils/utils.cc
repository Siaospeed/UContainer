#include "utils.h"

#include <arpa/inet.h>

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <string>

namespace utils {

bool RunCommand(const std::string& cmd) {
    if (std::system(cmd.c_str())) {
        return false;
    }
    return true;
}

bool PathExistOrCreate(const std::filesystem::path& path, std::error_code& ec) {
    if (!std::filesystem::exists(path)) {
        if (!std::filesystem::create_directories(path, ec)) {
            return false;
        }
    }
    return true;
}

bool IsValidContainerId(const std::string& container_id) {
    if (container_id.empty() || container_id.length() > 64) return false;
    return std::ranges::all_of(container_id, [](char c) {
        return std::isalnum(c) || c == '_' || c == '-';
    });
}

CidrType IsValidCidr(const std::string& cidr) {
    auto slash = cidr.find('/');
    if (slash == std::string::npos) return CidrType::INVALID;

    std::string addr = cidr.substr(0, slash);
    std::string prefix_str = cidr.substr(slash + 1);

    int prefix = 0;
    auto [ptr, ec] = std::from_chars(prefix_str.data(),
                                     prefix_str.data() + prefix_str.size(),
                                     prefix);
    if (ec != std::errc{} || ptr != prefix_str.data() + prefix_str.size()) {
        return CidrType::INVALID;
    }

    in_addr v4{};
    if (inet_pton(AF_INET, addr.c_str(), &v4) == 1) {
        return (prefix >= 0 && prefix <= 32) ? CidrType::IPV4 : CidrType::INVALID;
    }

    in6_addr v6{};
    if (inet_pton(AF_INET6, addr.c_str(), &v6) == 1) {
        return (prefix >= 0 && prefix <= 128) ? CidrType::IPV6 : CidrType::INVALID;
    }

    return CidrType::INVALID;
}

IpType IsValidIp(const std::string& ip) {
    in_addr v4{};
    if (inet_pton(AF_INET, ip.c_str(), &v4) == 1) return IpType::IPV4;

    in6_addr v6{};
    if (inet_pton(AF_INET6, ip.c_str(), &v6) == 1) return IpType::IPV6;

    return IpType::INVALID;
}
} // namespace utils
