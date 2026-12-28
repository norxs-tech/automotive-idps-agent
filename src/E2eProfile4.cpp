// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        E2eProfile4.cpp
 * @brief       Protect and check functions of AUTOSAR E2E Profile 4. The CRC table is
 *              computed by the compiler.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, AUTOSAR PRS E2E Protocol (R22-11), Profile 4
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "E2eProfile4.hpp"

#include "Wire.hpp"

namespace norxs {
namespace idps {

namespace {

constexpr uint32_t kPolynomialReflected = 0xC8DF352FU; // 0xF4ACFB13 with reversed bits
constexpr std::size_t kCounterPos = 2U;
constexpr std::size_t kDataIdPos  = 4U;
constexpr std::size_t kCrcPos     = 8U;

struct CrcTable
{
    uint32_t entry[256];

    constexpr CrcTable() noexcept : entry()
    {
        for (uint32_t i = 0U; i < 256U; ++i)
        {
            uint32_t crc = i;
            for (uint32_t bit = 0U; bit < 8U; ++bit)
            {
                crc = ((crc & 1U) != 0U) ? ((crc >> 1U) ^ kPolynomialReflected) : (crc >> 1U);
            }
            entry[i] = crc;
        }
    }
};

constexpr CrcTable kTable{};

bool lengthFits(std::size_t len, std::size_t offset) noexcept
{
    return (len <= kE2eP4MaxDataLen) && (offset <= len) && ((len - offset) >= kE2eP4HeaderLen);
}

/// CRC over everything except the field of the CRC itself.
uint32_t crcOf(const uint8_t* data, std::size_t len, std::size_t offset) noexcept
{
    const std::size_t crcEnd = offset + kE2eP4HeaderLen;
    const uint32_t    front  = crc32P4(data, offset + kCrcPos, 0U);
    return crc32P4(data + crcEnd, len - crcEnd, front);
}

} // namespace

uint32_t crc32P4(const uint8_t* data, std::size_t len, uint32_t previous) noexcept
{
    uint32_t crc = previous ^ 0xFFFFFFFFU;
    for (std::size_t i = 0U; i < len; ++i)
    {
        crc = kTable.entry[(crc ^ data[i]) & 0xFFU] ^ (crc >> 8U);
    }
    return crc ^ 0xFFFFFFFFU;
}

bool e2eP4Protect(uint8_t* data, std::size_t len, std::size_t offset, uint32_t dataId,
                  uint16_t counter) noexcept
{
    if ((data == nullptr) || (!lengthFits(len, offset)))
    {
        return false;
    }
    uint8_t* const header = data + offset;
    writeU16Be(header, static_cast<uint16_t>(len));
    writeU16Be(header + kCounterPos, counter);
    writeU32Be(header + kDataIdPos, dataId);
    writeU32Be(header + kCrcPos, crcOf(data, len, offset));
    return true;
}

E2eP4Status e2eP4Check(const uint8_t* data, std::size_t len, std::size_t offset, uint32_t dataId,
                       uint16_t maxDeltaCounter, E2eP4State& state) noexcept
{
    if ((data == nullptr) || (!lengthFits(len, offset)))
    {
        return E2eP4Status::kError;
    }
    const uint8_t* const header = data + offset;
    if ((readU16Be(header) != len) || (readU32Be(header + kDataIdPos) != dataId) ||
        (readU32Be(header + kCrcPos) != crcOf(data, len, offset)))
    {
        return E2eP4Status::kError;
    }

    const uint16_t counter = readU16Be(header + kCounterPos);
    const uint16_t delta   = static_cast<uint16_t>(counter - state.counter); // Wraps like the counter
    if (state.valid)
    {
        if (delta == 0U)
        {
            return E2eP4Status::kRepeated;
        }
        if (delta > maxDeltaCounter)
        {
            return E2eP4Status::kWrongSequence;
        }
    }
    const bool lost = state.valid && (delta != 1U);
    state.counter   = counter;
    state.valid     = true;
    return lost ? E2eP4Status::kOkSomeLost : E2eP4Status::kOk;
}

} // namespace idps
} // namespace norxs
