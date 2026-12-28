// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        E2eProfile4.hpp
 * @brief       AUTOSAR E2E Profile 4: a header of 12 bytes with length, counter, data ID and
 *              CRC-32P4. The profile finds errors of the transmission. It is no protection
 *              against somebody who knows the format, since the CRC has no key.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, AUTOSAR PRS E2E Protocol (R22-11), Profile 4
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_E2E_PROFILE4_HPP
#define NORXS_E2E_PROFILE4_HPP

#include <cstddef>
#include <cstdint>

namespace norxs {
namespace idps {

/// Length (2), counter (2), data ID (4), CRC (4), in network byte order.
static constexpr std::size_t kE2eP4HeaderLen = 12U;

/// Offset of the header in a SOME/IP message, counted from the client ID.
static constexpr std::size_t kE2eP4SomeIpOffset = 8U;

/// Largest protected data of the profile.
static constexpr std::size_t kE2eP4MaxDataLen = 4096U;

/// Counter of the last accepted message.
struct E2eP4State
{
    uint16_t counter;
    bool     valid; ///< false: the next message with a correct CRC sets the counter
};

enum class E2eP4Status : uint8_t
{
    kOk            = 0U, ///< Next counter
    kOkSomeLost    = 1U, ///< Counter within the allowed gap
    kRepeated      = 2U, ///< Same counter again
    kWrongSequence = 3U, ///< Counter outside the allowed gap
    kError         = 4U  ///< Length, data ID or CRC wrong
};

/// CRC-32P4 (polynomial 0xF4ACFB13, reflected, initial value and final XOR 0xFFFFFFFF).
/// @param previous  Result for the bytes in front, 0 for the first part.
uint32_t crc32P4(const uint8_t* data, std::size_t len, uint32_t previous) noexcept;

/**
 * @brief Write the header at data + offset over data[0..len-1].
 * @return false if the lengths do not fit.
 */
bool e2eP4Protect(uint8_t* data, std::size_t len, std::size_t offset, uint32_t dataId,
                  uint16_t counter) noexcept;

/**
 * @brief Check one message. The state follows accepted messages only, so that a repeated
 *        or an old message does not shift the reference for the ones that follow.
 */
E2eP4Status e2eP4Check(const uint8_t* data, std::size_t len, std::size_t offset, uint32_t dataId,
                       uint16_t maxDeltaCounter, E2eP4State& state) noexcept;

} // namespace idps
} // namespace norxs

#endif // NORXS_E2E_PROFILE4_HPP
