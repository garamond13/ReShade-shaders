#pragma once

#include "Common.h"

class Shader_hash
{
public:

    consteval Shader_hash(uint32_t hash) noexcept
    : m_hash(hash),
    m_guid(make_guid(hash))
    {
    }

public:

    constexpr const uint32_t& get_hash() const noexcept
    {
        return m_hash;
    }

    constexpr const GUID& get_guid() const noexcept
    {
        return m_guid;
    }

private:

    static consteval GUID make_guid(uint32_t hash) noexcept
    {
        GUID guid;

        // Expand the 32 bit hash into a well distributed 64 bit initial state.
        uint64_t state = (uint64_t)hash * 0xBF58476D1CE4E5B9;
    
        const uint64_t part1 = splitmix64(state);
        const uint64_t part2 = splitmix64(state);

        guid.Data1 = part1 & 0xFFFFFFFF;
        guid.Data2 = (part1 >> 32) & 0xFFFF;

        // Enforce RFC 4122 Version 4 and Variant 1 bits.
        guid.Data3 = ((part1 >> 48) & 0x0FFF) | 0x4000;
        guid.Data4[0] = (part2 & 0x3F) | 0x80;

        guid.Data4[1] = (part2 >> 8) & 0xFF;
        guid.Data4[2] = (part2 >> 16) & 0xFF;
        guid.Data4[3] = (part2 >> 24) & 0xFF;
        guid.Data4[4] = (part2 >> 32) & 0xFF;
        guid.Data4[5] = (part2 >> 40) & 0xFF;
        guid.Data4[6] = (part2 >> 48) & 0xFF;
        guid.Data4[7] = (part2 >> 56) & 0xFF;

        return guid;
    }

    static consteval uint64_t splitmix64(uint64_t& state) noexcept
    {
        state += 0x9E3779B97F4A7C15;
        uint64_t z = state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EB;
        return z ^ (z >> 31);
    }

private:

    const uint32_t m_hash;
    const GUID m_guid;
};
