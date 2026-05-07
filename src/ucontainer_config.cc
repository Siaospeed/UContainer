#include "ucontainer_config.h"

#include <optional>
#include <string>
#include <vector>

#include "third_party/CLI11/CLI11.hpp"
#include "utils.h"

std::optional<UContainerConfig> ParseArgs(int argc, char* argv[]) {
    CLI::App app("UContainer - A modern Linux container runtime", "UContainer");
    app.require_subcommand(1);

    UContainerConfig config;

    CLI::App* run_cmd = app.add_subcommand("run", "Run a command in a container");
    run_cmd->add_option("-m,--memory", config.memory_limit_bytes, "Memory limit (e.g., 100M, 2G)")
           ->transform(CLI::AsSizeValue(true));
    run_cmd->add_option("container_id", config.container_id, "ID of the container")->required();
    run_cmd->add_option("command", config.command, "Command to execute (e.g., /bin/sh)");

    CLI::App* reset_cmd = app.add_subcommand("reset", "Delete all files in container then create a new one");
    reset_cmd->add_option("container_id", config.container_id, "ID of the container")->required();
    std::string confirm_str;
    reset_cmd->add_option("force", confirm_str, "Confirm force reset (must type 'force')");

    try {
        app.parse(argc, argv);
    } catch (const CLI::ParseError& ex) {
        std::exit(app.exit(ex));
    }

    if (run_cmd->parsed()) {
        config.state = UContainerConfig::State::RUN;
    }
    else if (reset_cmd->parsed()) {
        if (confirm_str != "force") {
            LOG_FATAL("You must type \'sudo ucontainer reset <container_id> force\' to reset container");
            return std::nullopt;
        }
        config.force_reset = true;
        config.state = UContainerConfig::State::FORCE_RESET;
    }

    return config;
}
