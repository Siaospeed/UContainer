#include <iostream>

#include "ucontainer.h"
#include "ucontainer_config.h"
#include "ucontainer_process.h"
#include "utils.h"

int main(int argc, char* argv[]) {
    auto config_opt = ParseArgs(argc, argv);
    if (!config_opt) {
        LOG_FATAL("Failed to parse command arguments");
    }

    auto& config = config_opt.value();
    switch (config.state) {
        case UContainerConfig::State::RUN: {
            return UContainer(*config_opt).Run();
        }
        case UContainerConfig::State::FORCE_RESET:
            return UContainer(*config_opt).Run();
        case UContainerConfig::State::FAILED:
            break;
    }

    return 0;
}
