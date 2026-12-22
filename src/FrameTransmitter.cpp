// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        FrameTransmitter.cpp
 * @brief       Transmission through an AF_PACKET socket without a copy in the process.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, POSIX.1-2017, Linux packet(7), IEEE 802.1Q
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "FrameTransmitter.hpp"

#include "InterfaceIndex.hpp"
#include "Wire.hpp"

#include <array>
#include <cerrno>
#include <linux/if_packet.h>
#include <sys/socket.h>
#include <sys/uio.h>
#include <unistd.h>

namespace norxs {
namespace idps {

namespace {

constexpr std::size_t kMacAddressesLen = 12U;

iovec part(const uint8_t* data, std::size_t len) noexcept
{
    // sendmsg() only reads the data, its structure has no const variant.
    return {const_cast<uint8_t*>(data), len}; // NOLINT: socket API
}

} // namespace

FrameTransmitter::~FrameTransmitter() noexcept
{
    close();
}

bool FrameTransmitter::open(const char* ifname) noexcept
{
    close();
    m_fd = ::socket(AF_PACKET, SOCK_RAW | SOCK_CLOEXEC, 0); // Protocol 0: transmission only
    if (m_fd < 0)
    {
        return false;
    }
    sockaddr_ll address{};
    address.sll_family = AF_PACKET;
    if ((!interfaceIndex(m_fd, ifname, address.sll_ifindex)) ||
        (::bind(m_fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) != 0)) // NOLINT: socket API
    {
        const int reason = errno;
        close();
        errno = reason;
        return false;
    }
    return true;
}

void FrameTransmitter::close() noexcept
{
    if (m_fd >= 0)
    {
        (void)::close(m_fd);
        m_fd = -1;
    }
}

bool FrameTransmitter::send(const CapturedFrame& frame) noexcept
{
    if (frame.len <= kMacAddressesLen)
    {
        return false;
    }
    // cppcheck-suppress variableScope ; sendmsg() reads the tag at the end of the function
    std::array<uint8_t, 4U> tag{};
    std::array<iovec, 3U>   parts{};
    std::size_t             count = 0U;
    std::size_t             total = frame.len;

    if (frame.hasVlanTag)
    {
        writeU16Be(tag.data(), frame.vlanTpid);
        writeU16Be(tag.data() + 2, frame.vlanTci);
        parts[0] = part(frame.data, kMacAddressesLen);
        parts[1] = part(tag.data(), tag.size());
        parts[2] = part(frame.data + kMacAddressesLen, frame.len - kMacAddressesLen);
        count    = 3U;
        total += tag.size();
    }
    else
    {
        parts[0] = part(frame.data, frame.len);
        count    = 1U;
    }

    msghdr message{};
    message.msg_iov    = parts.data();
    message.msg_iovlen = count;
    return ::sendmsg(m_fd, &message, MSG_DONTWAIT) == static_cast<ssize_t>(total);
}

} // namespace idps
} // namespace norxs
