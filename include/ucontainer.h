#ifndef UCONTAINER_UCONTAINER_H_
#define UCONTAINER_UCONTAINER_H_

#include <optional>

#include "ucontainer_config.h"
#include "ucontainer_network.h"
#include "ucontainer_process.h"

class UContainer {
public:
    explicit UContainer(UContainerConfig config);
    int Run();

private:
    UContainerConfig config_;
    std::optional<UContainerNetwork> network_;
    UContainerProcess process_;
};

#endif // !UCONTAINER_UCONTAINER_H_
