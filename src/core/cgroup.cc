#include "cgroup.h"

#include <fstream>

#include "utils.h"

namespace cgroup {

[[nodiscard]] std::optional<CgroupGuard> ApplyLimits(pid_t child_pid, const UContainerConfig& config) {
    std::filesystem::path cgroup_base_path = "/sys/fs/cgroup/ucontainer";
    auto cgroup_path = cgroup_base_path / config.container_id;

    if (std::error_code ec; !utils::PathExistOrCreate(cgroup_base_path, ec)) {
        LOG_ERROR(ec.message());
        return std::nullopt;
    }

    std::ofstream subtree(cgroup_base_path / "cgroup.subtree_control");
    if (!subtree) {
        LOG_ERROR("Failed to open cgroup subtree_control");
    }
    subtree << "+memory +pids";
    subtree.close();

    if (std::error_code ec; !utils::PathExistOrCreate(cgroup_path, ec)) {
        LOG_ERROR(ec.message());
        return std::nullopt;
    }

    std::ofstream mem_limit(cgroup_path / "memory.max");
    if (!mem_limit) {
        LOG_ERROR("Failed to open cgroup memory.max");
        return std::nullopt;
    }
    mem_limit << config.memory_limit_bytes;
    mem_limit.close();

    std::ofstream procs(cgroup_path / "cgroup.procs");
    if (!procs) {
        LOG_ERROR("Failed to open cgroup.procs");
        return std::nullopt;
    }
    procs << child_pid;
    procs.close();

    return CgroupGuard(std::move(cgroup_path));
}
} // namespace cgroup
