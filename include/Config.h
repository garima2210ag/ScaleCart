#pragma once

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#endif

#include <cstdlib>
#include <string>
#include <stdexcept>

namespace Config {

inline std::string get(
    const char* name,
    const std::string& fallback
) {
    const char* value = std::getenv(name);

    return (value && *value)
        ? std::string(value)
        : fallback;
}

inline int getInt(
    const char* name,
    int fallback
) {
    return std::stoi(
        get(name, std::to_string(fallback))
    );
}

inline std::string resolveIPv4(
    const std::string& host
) {
#ifdef _WIN32
    WSADATA data;

    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        throw std::runtime_error(
            "Winsock initialization failed"
        );
    }
#endif

    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* result = nullptr;

    int status = getaddrinfo(
        host.c_str(),
        nullptr,
        &hints,
        &result
    );

    if (status != 0 || result == nullptr) {
#ifdef _WIN32
        WSACleanup();
#endif
        throw std::runtime_error(
            "Cannot resolve hostname: " + host
        );
    }

    char ip[INET_ADDRSTRLEN]{};

    auto* address =
        reinterpret_cast<sockaddr_in*>(
            result->ai_addr
        );

    const char* converted = inet_ntop(
        AF_INET,
        &address->sin_addr,
        ip,
        sizeof(ip)
    );

    std::string resolved =
        converted ? std::string(ip) : "";

    freeaddrinfo(result);

#ifdef _WIN32
    WSACleanup();
#endif

    if (resolved.empty()) {
        throw std::runtime_error(
            "IPv4 conversion failed: " + host
        );
    }

    return resolved;
}

}