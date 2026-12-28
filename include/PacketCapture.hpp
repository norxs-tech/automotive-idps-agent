// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        PacketCapture.hpp
 * @brief       Receives all frames of a network interface through an AF_PACKET socket with a
 *              TPACKET_V3 ring that the process shares with the kernel. The frames are copies
 *              made by the kernel; capturing does not stop them.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, POSIX.1-2017, Linux packet(7)
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_PACKET_CAPTURE_HPP
#define NORXS_PACKET_CAPTURE_HPP

#include "RxRing.hpp"

#include <cstddef>
#include <cstdint>

namespace norxs {
namespace idps {

static constexpr uint32_t kRxBlockCount = 64U;
static constexpr uint32_t kRxBlockSize  = 16384U; ///< Multiple of the page size (4 KiB)

/// Time after which the kernel hands over a block that is not full.
static constexpr uint32_t kRxBlockTimeoutMs = 1U;

class PacketCapture
{
public:
    PacketCapture() noexcept = default;
    ~PacketCapture() noexcept;

    /**
     * @brief Open the interface in promiscuous mode. Needs CAP_NET_RAW.
     *
     *        The socket is bound to the interface before it receives anything, so that no
     *        frame of another interface gets into the ring.
     *
     * @param ifname         Name of the interface.
     * @param receivedOnly   true: leave out the frames that this host sends on the
     *                       interface. Needed for forwarding, to avoid a loop.
     * @return false if a step failed. The object is closed then, errno gives the reason.
     */
    bool open(const char* ifname, bool receivedOnly) noexcept;

    void close() noexcept;

    /// @return false if there is no frame. The frame is valid until the next call.
    bool next(CapturedFrame& frame) noexcept { return m_ring.next(frame); }

    /// Descriptor for poll(), -1 if closed.
    int fd() const noexcept { return m_fd; }

    /// Read and clear a pending error of the socket, for example ENETDOWN.
    int takeError() noexcept;

    /// Frames that the kernel has discarded because the ring was full, since open().
    uint64_t kernelDrops() noexcept;

private:
    bool configure(const char* ifname, bool receivedOnly) noexcept;

    int      m_fd{-1};
    void*    m_memory{nullptr};
    uint64_t m_kernelDrops{0U};
    RxRing   m_ring{};

    PacketCapture(const PacketCapture&)            = delete;
    PacketCapture& operator=(const PacketCapture&) = delete;
};

} // namespace idps
} // namespace norxs

#endif // NORXS_PACKET_CAPTURE_HPP
