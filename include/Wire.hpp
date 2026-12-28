// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        Wire.hpp
 * @brief       Reads and writes of integers in network byte order, without alignment
 *              requirements.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_WIRE_HPP
#define NORXS_WIRE_HPP

#include <cstdint>

namespace norxs {
namespace idps {

inline uint16_t readU16Be(const uint8_t* p) noexcept
{
    return static_cast<uint16_t>((static_cast<uint32_t>(p[0]) << 8U) | p[1]);
}

inline uint32_t readU32Be(const uint8_t* p) noexcept
{
    return (static_cast<uint32_t>(p[0]) << 24U) | (static_cast<uint32_t>(p[1]) << 16U) |
           (static_cast<uint32_t>(p[2]) << 8U) | static_cast<uint32_t>(p[3]);
}

inline void writeU16Be(uint8_t* p, uint16_t v) noexcept
{
    p[0] = static_cast<uint8_t>(v >> 8U);
    p[1] = static_cast<uint8_t>(v & 0xFFU);
}

inline void writeU32Be(uint8_t* p, uint32_t v) noexcept
{
    writeU16Be(p, static_cast<uint16_t>(v >> 16U));
    writeU16Be(p + 2, static_cast<uint16_t>(v & 0xFFFFU));
}

} // namespace idps
} // namespace norxs

#endif // NORXS_WIRE_HPP
