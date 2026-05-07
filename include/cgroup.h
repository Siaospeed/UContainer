#ifndef UCONTAINER_CGROUP_H_
#define UCONTAINER_CGROUP_H_

#include <filesystem>
#include <iostream>
#include <optional>
#include <system_error>

#include "ucontainer_config.h"
#include "utils.h"

namespace cgroup {

class CgroupGuard {
public:
    explicit CgroupGuard(std::filesystem::path path) : path_(std::move(path)) {}

    ~CgroupGuard() {
        std::error_code ec;
        std::filesystem::remove(path_, ec);
        if (ec) LOG_ERROR(ec.message());
    }

    CgroupGuard(const CgroupGuard&) = delete;
    CgroupGuard& operator=(const CgroupGuard&) = delete;

    CgroupGuard(CgroupGuard&&) = default;
    CgroupGuard& operator=(CgroupGuard&&) = default;

private:
    std::filesystem::path path_;
};

[[nodiscard]] std::optional<CgroupGuard> ApplyLimits(pid_t child_pid, const UContainerConfig& config);
}

#endif // !UCONTAINER_CGROUP_H_
