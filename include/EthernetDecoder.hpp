// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        EthernetDecoder.hpp
 * @brief       Finds the UDP or TCP payload in an Ethernet frame. Handles up to two VLAN
 *              tags, IPv4 options and the extension headers of IPv6, and names the cases
 *              in which the payload cannot be judged.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, IEEE 802.3, IEEE 802.1Q, RFC 791, RFC 8200, RFC 768
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_ETHERNET_DECODER_HPP
#define NORXS_ETHERNET_DECODER_HPP

#include <cstddef>
#include <cstdint>

namespace norxs {
namespace idps {

/// What an Ethernet frame carries.
enum class PacketKind : uint8_t
{
    kNotIp     = 0U, ///< ARP, gPTP, MACsec and everything else that is not IP
    kUdp       = 1U, ///< UDP over IPv4, all fields of Datagram are valid
    kTcp       = 2U, ///< TCP over IPv4, addresses and ports are valid
    kIpv6Ports = 3U, ///< UDP or TCP over IPv6, only the ports are valid
    kOtherIp   = 4U, ///< Another protocol over IP, for example ICMP
    kFragment  = 5U, ///< Fragment of an IP packet, the ports are not known
    kMalformed = 6U  ///< The headers contradict each other or the length of the frame
};

struct Datagram
{
    PacketKind     kind;
    uint32_t       sourceIpv4;      ///< Host byte order, 0 if there is none
    uint32_t       destinationIpv4;
    uint16_t       sourcePort;
    uint16_t       destinationPort;
    const uint8_t* payload;         ///< UDP payload in the frame, no copy
    std::size_t    payloadLen;
};

class EthernetDecoder
{
public:
    /**
     * @param frame  Frame from the destination MAC address on, without the FCS.
     * @param len    Number of captured bytes.
     */
    static Datagram decode(const uint8_t* frame, std::size_t len) noexcept;

    EthernetDecoder()  = delete;
    ~EthernetDecoder() = delete;
};

} // namespace idps
} // namespace norxs

#endif // NORXS_ETHERNET_DECODER_HPP
