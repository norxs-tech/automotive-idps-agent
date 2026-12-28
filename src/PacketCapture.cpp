// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        PacketCapture.cpp
 * @brief       Set-up of the AF_PACKET socket and its receive ring.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, POSIX.1-2017, Linux packet(7)
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "PacketCapture.hpp"

#include "InterfaceIndex.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <unistd.h>

namespace norxs {
namespace idps {

namespace {

constexpr std::size_t kRingBytes = static_cast<std::size_t>(kRxBlockSize) * kRxBlockCount;

template <typename T>
bool setOption(int fd, int name, const T& value) noexcept
{
    return ::setsockopt(fd, SOL_PACKET, name, &value, sizeof(value)) == 0;
}

} // namespace

PacketCapture::~PacketCapture() noexcept
{
    close();
}

bool PacketCapture::open(const char* ifname, bool receivedOnly) noexcept
{
    close();
    if (!configure(ifname, receivedOnly))
    {
        const int reason = errno;
        close();
        errno = reason;
        return false;
    }
    return true;
}

bool PacketCapture::configure(const char* ifname, bool receivedOnly) noexcept
{
    // Protocol 0: the socket receives nothing until bind().
    m_fd = ::socket(AF_PACKET, SOCK_RAW | SOCK_CLOEXEC, 0);
    if (m_fd < 0)
    {
        return false;
    }
    int ifindex = 0;
    if (!interfaceIndex(m_fd, ifname, ifindex))
    {
        return false;
    }

    tpacket_req3 req{};
    req.tp_block_size       = kRxBlockSize;
    req.tp_block_nr         = kRxBlockCount;
    req.tp_frame_size       = 2048U; // Only a unit for the kernel, frames may be longer
    req.tp_frame_nr         = (kRxBlockSize / req.tp_frame_size) * kRxBlockCount;
    req.tp_retire_blk_tov   = kRxBlockTimeoutMs;
    const int version       = TPACKET_V3;
    const int ignoreOutgoing = 1;
    if ((!setOption(m_fd, PACKET_VERSION, version)) || (!setOption(m_fd, PACKET_RX_RING, req)) ||
        (receivedOnly && (!setOption(m_fd, PACKET_IGNORE_OUTGOING, ignoreOutgoing))))
    {
        return false;
    }

    void* const memory = ::mmap(nullptr, kRingBytes, PROT_READ | PROT_WRITE, MAP_SHARED, m_fd, 0);
    if (memory == MAP_FAILED)
    {
        return false;
    }
    m_memory = memory;

    packet_mreq promiscuous{};
    promiscuous.mr_ifindex = ifindex;
    promiscuous.mr_type    = PACKET_MR_PROMISC;

    sockaddr_ll address{};
    address.sll_family   = AF_PACKET;
    address.sll_protocol = htons(ETH_P_ALL);
    address.sll_ifindex  = ifindex;
    if ((!setOption(m_fd, PACKET_ADD_MEMBERSHIP, promiscuous)) ||
        (::bind(m_fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0)) // NOLINT: socket API
    {
        return false;
    }
    m_ring.attach(static_cast<uint8_t*>(memory), kRxBlockSize, kRxBlockCount);
    return true;
}

void PacketCapture::close() noexcept
{
    m_ring.attach(nullptr, 0U, 0U);
    if (m_memory != nullptr)
    {
        (void)::munmap(m_memory, kRingBytes);
        m_memory = nullptr;
    }
    if (m_fd >= 0)
    {
        (void)::close(m_fd);
        m_fd = -1;
    }
    m_kernelDrops = 0U;
}

int PacketCapture::takeError() noexcept
{
    int       error = 0;
    socklen_t len   = sizeof(error);
    return (::getsockopt(m_fd, SOL_SOCKET, SO_ERROR, &error, &len) == 0) ? error : errno;
}

uint64_t PacketCapture::kernelDrops() noexcept
{
    tpacket_stats_v3 stats{}; // The kernel resets its counters with every read
    socklen_t        len = sizeof(stats);
    if (::getsockopt(m_fd, SOL_PACKET, PACKET_STATISTICS, &stats, &len) == 0)
    {
        m_kernelDrops += stats.tp_drops;
    }
    return m_kernelDrops;
}

} // namespace idps
} // namespace norxs
