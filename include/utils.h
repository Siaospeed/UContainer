#ifndef UCONTAINER_UTILS_H_
#define UCONTAINER_UTILS_H_

#include <filesystem>
#include <string>
#include <system_error>

#define ANSI_COLOR_RED     "\x1b[31m"
#define ANSI_COLOR_GREEN   "\x1b[32m"
#define ANSI_COLOR_YELLOW  "\x1b[33m"
#define ANSI_COLOR_RESET   "\x1b[0m"

#ifdef NDEBUG
#define LOG_DEBUG(msg) do {} while(0)
#else // NDEBUG
#define LOG_DEBUG(msg) std::cerr << "[DEBUG] " << msg << "\n"
#endif // !NDEBUG
#define LOG_INFO(msg)  std::cout << ANSI_COLOR_GREEN  << "[INFO]  " << ANSI_COLOR_RESET << msg << "\n"
#define LOG_WARN(msg)  std::cerr << ANSI_COLOR_YELLOW << "[WARN]  " << ANSI_COLOR_RESET << msg << "\n"
#define LOG_ERROR(msg) std::cerr << ANSI_COLOR_RED    << "[ERROR] " << ANSI_COLOR_RESET << msg << "\n"
#define LOG_FATAL(msg) \
    do { \
        std::cerr << ANSI_COLOR_RED << "[FATAL] " << msg \
                  << " (" << __FILE__ << ":" << __LINE__ << ")" \
                  << ANSI_COLOR_RESET << "\n"; \
        std::exit(EXIT_FAILURE); \
    } while(0)

enum class CidrType {
    INVALID,
    IPV4,
    IPV6
};

enum class IpType {
    INVALID,
    IPV4,
    IPV6
};

namespace utils {

bool RunCommand(const std::string& cmd);
bool PathExistOrCreate(const std::filesystem::path& path, std::error_code& ec);

bool IsValidContainerId(const std::string& container_id);
CidrType IsValidCidr(const std::string& cidr);
IpType IsValidIp(const std::string& ip);
} // namespace utils

#endif // !UCONTAINER_UTILS_H_
