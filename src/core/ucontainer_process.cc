#include "ucontainer_process.h"

#include <pty.h>
#include <sched.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "terminal_state_guard.h"
#include "utils.h"

UContainerProcess::UContainerProcess(const UContainerConfig& config)
        : config_(config),
          container_base_path_(kBasePath / ("u_" + config_.container_id)) {
}

UContainerProcess::~UContainerProcess() {
}

int UContainerProcess::ContainerMain() {
    if (!SetupRootfs()) {
        return -1;
    }

    if (mount("proc", "/proc", "proc", 0, nullptr)) {
        std::string msg = "mount failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
        return -1;
    }

    setsid();

    if (ioctl(slave_fd_, TIOCSCTTY, 0) == -1) {
        std::string msg = "ioctl TIOCSCTTY failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
        return -1;
    }

    dup2(slave_fd_, STDIN_FILENO);
    dup2(slave_fd_, STDOUT_FILENO);
    dup2(slave_fd_, STDERR_FILENO);

    close(master_fd_);

    std::vector<char*> c_args;
    for (auto& str : config_.command) {
        c_args.push_back(const_cast<char*>(str.data()));
    }
    c_args.push_back(nullptr);

    setenv("TERM", "xterm-256color", 1);
    setenv("PATH", "/bin:/usr/bin:/sbin:/usr/sbin", 1);

    if (execvp(c_args[0], c_args.data())) {
        std::string msg = "execvp failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
        return -1;
    }

    return 0;
}

pid_t UContainerProcess::Spawn() {
    if (!utils::IsValidContainerId(config_.container_id)) {
        LOG_ERROR("Invalid container ID format. Alphanumeric, '_', and '-' only");
        return -1;
    }

    if (std::error_code ec; !utils::PathExistOrCreate(container_base_path_, ec)) {
        LOG_ERROR(ec.message());
        return -1;
    }

    if (!PrepareRootfs(config_.force_reset)) {
        return -1;
    }

    try {
        container_stack_mem_ = std::make_unique<char[]>(container_stack_mem_size_);
    }
    catch (std::bad_alloc& ex) {
        std::string msg = "Allocate stack memory failed: ";
        msg.append(ex.what());
        LOG_FATAL(msg);
    }

    char pts_name[128] = {};
    if (openpty(&master_fd_, &slave_fd_, pts_name, nullptr, nullptr)) {
        std::string msg = "openpty failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
    }

    int flags = SIGCHLD | CLONE_NEWUTS | CLONE_NEWPID | CLONE_NEWNS | CLONE_NEWNET;
    child_pid_ = clone(CloneCallbackWrapper,
                       container_stack_mem_.get() + container_stack_mem_size_,
                       flags,
                       this);

    if (child_pid_ == -1) {
        std::string msg = "clone failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
    }

    close(slave_fd_);

    return child_pid_;
}

int UContainerProcess::Attach() {
    {
        TerminalStateGuard terminal_state_guard;
        if (!HandlePtsIO()) {
            return -1;
        }
    }

    LOG_INFO("Container shell exited. Reaping zombie process...");

    if (waitpid(child_pid_, nullptr, __WALL) == -1) {
        std::string msg = "waitpid failed: ";
        msg.append(std::strerror(errno));
        LOG_ERROR(msg);
    }

    LOG_INFO("Container stopped safely");

    return 0;
}

bool UContainerProcess::SetupRootfs() {
    auto image_dir = kBasePath / "images" / config_.container_image;
    auto upper_dir = container_base_path_ / "upper";
    auto work_dir = container_base_path_ / "work";
    auto merged_dir = container_base_path_ / "merged";

    auto old_root_path = merged_dir / ".old_root";

    if (mount(nullptr, "/", nullptr, MS_PRIVATE | MS_REC, nullptr)) {
        std::string msg = "mount failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
        return false;
    }

    std::string mount_overlayfs_cmd;
    mount_overlayfs_cmd.append("lowerdir=").append(image_dir.string())
                       .append(",upperdir=").append(upper_dir.string())
                       .append(",workdir=").append(work_dir.string());

    if (mount("overlay", merged_dir.c_str(), "overlay", 0, mount_overlayfs_cmd.c_str())) {
        std::string msg = "overlayfs mount failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
        return false;
    }

    InjectDns(merged_dir);

    if (std::error_code ec; !utils::PathExistOrCreate(old_root_path, ec)) {
        LOG_FATAL(ec.message());
        return false;
    }

    if (pivot_root(merged_dir.c_str(), old_root_path.c_str())) {
        std::string msg = "pivot_root failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
        return false;
    }

    if (chdir("/")) {
        std::string msg = "chdir failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
        return false;
    }

    if (umount2("/.old_root", MNT_DETACH)) {
        std::string msg = "umount2 failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
        return false;
    }

    if (rmdir("/.old_root")) {
        std::string msg = "rmdir failed: ";
        msg.append(std::strerror(errno));
        LOG_FATAL(msg);
        return false;
    }

    return true;
}

bool UContainerProcess::PrepareRootfs(bool force_reset) {
    auto image_dir = kBasePath / "images" / config_.container_image;
    auto download_path = kBasePath / "images" / "dl";
    auto alpine_tar_path = download_path / "alpine-minirootfs.tar.gz";
    auto upper_dir = container_base_path_ / "upper";
    auto work_dir = container_base_path_ / "work";
    auto merged_dir = container_base_path_ / "merged";

    if (container_base_path_ == "/" || container_base_path_ == kBasePath) {
        std::string msg = "Security assertion failed! Refusing to remove: ";
        msg.append(container_base_path_);
        LOG_FATAL(msg);
    }

    if (std::error_code ec; !utils::PathExistOrCreate(image_dir, ec) ||
                            !utils::PathExistOrCreate(download_path, ec)) {
        LOG_ERROR(ec.message());
        return false;
    }

    if (!std::filesystem::exists(alpine_tar_path) || !std::filesystem::exists(image_dir / "bin")) {
        LOG_INFO("Downloading Alpine mini rootfs...");
        std::string dl_cmd = "wget -qO " + alpine_tar_path.string() + ' ' + std::string(config_.alpine_download_url);
        if (!utils::RunCommand(dl_cmd)) {
            LOG_ERROR("Failed to download Alpine image");
            return false;
        }

        LOG_INFO("Extracting rootfs for container " + config_.container_id + "...");
        std::string tar_cmd = "tar -xf " + alpine_tar_path.string() + " -C " + image_dir.string();
        if (!utils::RunCommand(tar_cmd)) {
            LOG_ERROR("Failed to extract rootfs");
            return false;
        }
    }

    if (force_reset) {
        LOG_INFO("Rootfs is reset requested. Cleaning up...");

        if (std::error_code ec; std::filesystem::remove_all(upper_dir, ec)) {
            if (ec) {
                LOG_ERROR(ec.message());
                return false;
            }
        }
        if (std::error_code ec; std::filesystem::remove_all(work_dir, ec)) {
            if (ec) {
                LOG_ERROR(ec.message());
                return false;
            }
        }
        if (std::error_code ec; std::filesystem::remove_all(merged_dir, ec)) {
            if (ec) {
                LOG_ERROR(ec.message());
                return false;
            }
        }
    }

    std::error_code ec;
    utils::PathExistOrCreate(upper_dir, ec);
    utils::PathExistOrCreate(work_dir, ec);
    utils::PathExistOrCreate(merged_dir, ec);

    return true;
}

void UContainerProcess::InjectDns(const std::filesystem::path& root_path) {
    auto container_resolv_path = root_path / "etc" / "resolv.conf";
    std::ofstream container_resolv(container_resolv_path);

    if (!container_resolv) {
        LOG_WARN("Failed to open container resolv.conf");
        return;
    }

    std::ifstream host_resolv("/etc/resolv.conf");
    bool has_valid_dns = false;

    if (host_resolv) {
        std::string line;
        while (std::getline(host_resolv, line)) {
            // Ignore blank line or comments
            if (line.empty() || line[0] == '#' || line[0] == ';') continue;

            // Ignore loopback nameserver
            if (line.find("nameserver 127.") != std::string::npos) {
                std::string msg = "Blocked local DNS stub: ";
                msg.append(line);
                LOG_WARN(msg);
                continue;
            }

            if (line.find("nameserver") != std::string::npos) {
                container_resolv << line << "\n";
                has_valid_dns = true;
            }
        }
    }

    if (!has_valid_dns) {
        LOG_INFO("No public DNS found on host, using fallback DNS");
        container_resolv << "nameserver 8.8.8.8\n";
        container_resolv << "nameserver 1.1.1.1\n";
        container_resolv << "nameserver 2001:4860:4860::8888\n";
    }

    container_resolv.close();
}

bool UContainerProcess::HandlePtsIO() {
    int epoll_fd = epoll_create1(0);
    epoll_event event;
    event.events = EPOLLIN;
    event.data.fd = master_fd_;
    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, master_fd_, &event);

    event.events = EPOLLIN;
    event.data.fd = STDIN_FILENO;
    epoll_ctl(epoll_fd, EPOLL_CTL_ADD, STDIN_FILENO, &event);

    epoll_event events[16] = {};
    for (;;) {
        int ready_count = epoll_wait(epoll_fd, events, 16, -1);

        for (size_t i = 0; i < ready_count; i++) {
            int active_fd = events[i].data.fd;

            if (active_fd == STDIN_FILENO) {
                char buffer[1024] = {};
                ssize_t n = read(active_fd, buffer, sizeof(buffer));
                write(master_fd_, buffer, n);
            }
            else if (active_fd == master_fd_) {
                char buffer[1024] = {};
                ssize_t n = read(master_fd_, buffer, sizeof(buffer));
                if (n == 0) {
                    close(epoll_fd);
                    return true;
                }
                else if (n < 0) {
                    close(epoll_fd);
                    if (errno == EIO) {
                        return true;
                    }

                    LOG_ERROR(std::strerror(errno));
                    return false;
                }
                write(STDOUT_FILENO, buffer, n);
            }
        }
    }
}
