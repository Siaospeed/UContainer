#ifndef UCONTAINER_UCONTAINER_PROCESS_H_
#define UCONTAINER_UCONTAINER_PROCESS_H_

#include <sys/types.h>

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <memory>
#include <vector>

#include "ucontainer_config.h"

class UContainerProcess {
public:
    UContainerProcess(const UContainerConfig& config);
    ~UContainerProcess();

    UContainerProcess(const UContainerProcess&) = delete;
    UContainerProcess& operator=(const UContainerProcess&) = delete;

    pid_t Spawn();
    int Attach();

private:
    static int CloneCallbackWrapper(void* args) {
        auto* wrapper = static_cast<UContainerProcess*>(args);
        return wrapper->ContainerMain();
    }

    static bool IsValidRootfs(const std::filesystem::path& root_path) {
        auto shell_path = root_path / "bin" / "busybox";
        auto etc_path = root_path / "etc";

        return std::filesystem::exists(shell_path) && std::filesystem::exists(etc_path);
    }

    static long pivot_root(const char* new_root, const char* put_old) {
        return syscall(SYS_pivot_root, new_root, put_old);
    }

    const UContainerConfig& config_;
    inline static const std::filesystem::path kBasePath = "/var/lib/ucontainer";
    std::filesystem::path container_base_path_;

    size_t container_stack_mem_size_ = 8 * 1024 * 1024;
    std::unique_ptr<char[]> container_stack_mem_;

    pid_t child_pid_ = -1;
    int master_fd_ = -1;
    int slave_fd_ = -1;

    int ContainerMain();
    bool SetupRootfs();
    bool PrepareRootfs(bool force_reset);
    void InjectDns(const std::filesystem::path& root_path);
    bool HandlePtsIO();
};

#endif // !UCONTAINER_UCONTAINER_PROCESS_H_
