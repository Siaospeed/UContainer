cmake_minimum_required(VERSION 3.25)
project(UContainer)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -mtune=native")

include_directories(
        include/
)

add_executable(ucontainer
        src/core/cgroup.cc
        src/core/ucontainer.cc
        src/core/ucontainer_network.cc
        src/core/ucontainer_process.cc
        src/utils/utils.cc
        src/main.cc
        src/ucontainer_config.cc
)

