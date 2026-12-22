// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        FrameTransmitter.hpp
 * @brief       Sends accepted frames on the second interface of the in-line mode and puts the
 *              VLAN tag back that the kernel has taken out on reception.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, POSIX.1-2017, Linux packet(7), IEEE 802.1Q
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_FRAME_TRANSMITTER_HPP
#define NORXS_FRAME_TRANSMITTER_HPP

#include "RxRing.hpp"

#include <cstdint>

namespace norxs {
namespace idps {

class FrameTransmitter
{
public:
    FrameTransmitter() noexcept = default;
    ~FrameTransmitter() noexcept;

    /// Needs CAP_NET_RAW. @return false with errno, the object is closed then.
    bool open(const char* ifname) noexcept;
    void close() noexcept;

    /// @return false if the frame could not be queued. It is lost then.
    bool send(const CapturedFrame& frame) noexcept;

private:
    int m_fd{-1};

    FrameTransmitter(const FrameTransmitter&)            = delete;
    FrameTransmitter& operator=(const FrameTransmitter&) = delete;
};

} // namespace idps
} // namespace norxs

#endif // NORXS_FRAME_TRANSMITTER_HPP
