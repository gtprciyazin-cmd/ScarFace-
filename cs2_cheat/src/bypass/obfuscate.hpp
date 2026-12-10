#pragma once
#include <array>
#include <cstdint>
#include <cstring>

// Compile-time XOR string obfuscation.
// Strings like "cs2.exe", "client.dll", "Counter-Strike 2" should not appear
// as plain text in the .rdata section of the binary.
//
// Usage:
//   auto s = XS("Counter-Strike 2");  // decrypts lazily
//   const char* p = s.get();          // returns decrypted C string
//
// The key is derived from __COUNTER__ so each invocation uses a different key.

namespace bypass {

template<size_t N>
struct XorStr {
    std::array<char, N+1> buf;
    uint8_t key;

    consteval XorStr(const char (&src)[N+1], uint8_t k) : buf{}, key{k} {
        for (size_t i = 0; i < N; ++i)
            buf[i] = static_cast<char>(src[i] ^ k);
        buf[N] = static_cast<char>(0 ^ k); // encrypted null
    }

    // Decrypt in-place (idempotent: XOR twice = original).
    const char* get() const {
        static thread_local char dec[N+1];
        for (size_t i = 0; i <= N; ++i)
            dec[i] = static_cast<char>(buf[i] ^ key);
        return dec;
    }

    // Implicit conversion for convenience
    operator const char*() const { return get(); }
};

} // namespace bypass

// Helper macro — different key per usage site via __COUNTER__
#define XS(s) ::bypass::XorStr<sizeof(s)-1>((s), static_cast<uint8_t>(__COUNTER__ * 7u + 0x5Bu))
