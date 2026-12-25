#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/rand.h>
#include <openssl/sha.h>
#endif

#include "sessions/session_manager.h"

#include <array>
#include <stdexcept>

std::string session_manager::generate_session_id() {
    std::array<unsigned char, 32> seed{}, digest{};
#ifdef _WIN32
    if (BCryptGenRandom(nullptr, seed.data(), static_cast<ULONG>(seed.size()),
                        BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0 ||
        BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, seed.data(), static_cast<ULONG>(seed.size()),
                   digest.data(), static_cast<ULONG>(digest.size())) < 0)
#else
    if (RAND_bytes(seed.data(), static_cast<int>(seed.size())) != 1 ||
        !SHA256(seed.data(), seed.size(), digest.data()))
#endif
        throw std::runtime_error("Cannot generate SHA-256 session ID");

    constexpr char hex[] = "0123456789abcdef";
    std::string id;
    id.reserve(digest.size() * 2);
    for (const auto byte : digest) {
        id += hex[byte >> 4];
        id += hex[byte & 0xf];
    }
    return id;
}
