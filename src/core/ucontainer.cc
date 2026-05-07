#include "ucontainer.h"

#include "cgroup.h"

UContainer::UContainer(UContainerConfig config)
    : config_(std::move(config)), process_(config_) {

}

int UContainer::Run() {
    pid_t child_pid = process_.Spawn();
    if (child_pid == -1) {
        return -1;
    }

    auto cgroup = cgroup::ApplyLimits(child_pid, config_);
    if (!cgroup) {
        return -1;
    }

    network_.emplace(child_pid, config_);
    if (!network_->SetupNetwork()) {
        return -1;
    }

    return process_.Attach();
}
