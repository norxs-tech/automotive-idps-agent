// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        EthernetDecoder.cpp
 * @brief       Decoder for Ethernet, VLAN, IPv4, IPv6, UDP and TCP headers. Every length is
 *              compared with the bytes that are left before a field is read.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, IEEE 802.3, IEEE 802.1Q, RFC 791, RFC 8200, RFC 768
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "EthernetDecoder.hpp"

#include "Wire.hpp"

namespace norxs {
namespace idps {

namespace {

constexpr std::size_t kMacAddressesLen = 12U;
constexpr std::size_t kEtherTypeLen    = 2U;
constexpr std::size_t kVlanTagLen      = 4U;
constexpr std::size_t kMaxVlanTags     = 2U;
constexpr std::size_t kMaxIpv6Headers  = 4U;
constexpr std::size_t kIpv4MinLen      = 20U;
constexpr std::size_t kIpv6HeaderLen   = 40U;
constexpr std::size_t kUdpHeaderLen    = 8U;
constexpr std::size_t kTcpMinLen       = 20U;

constexpr uint16_t kTypeIpv4  = 0x0800U;
constexpr uint16_t kTypeIpv6  = 0x86DDU;
constexpr uint16_t kTypeVlan  = 0x8100U;
constexpr uint16_t kTypeQinQ  = 0x88A8U;

constexpr uint8_t kProtoHopByHop = 0U;
constexpr uint8_t kProtoTcp      = 6U;
constexpr uint8_t kProtoUdp      = 17U;
constexpr uint8_t kProtoRouting  = 43U;
constexpr uint8_t kProtoFragment = 44U;
constexpr uint8_t kProtoDestOpts = 60U;

/// UDP or TCP header at p. kind becomes kMalformed if the lengths do not fit.
void decodePorts(const uint8_t* p, std::size_t len, uint8_t protocol, Datagram& out) noexcept
{
    const std::size_t minLen = (protocol == kProtoUdp) ? kUdpHeaderLen : kTcpMinLen;
    if (len < minLen)
    {
        return;
    }
    out.sourcePort      = readU16Be(p);
    out.destinationPort = readU16Be(p + 2);

    if (protocol == kProtoTcp)
    {
        out.kind = PacketKind::kTcp;
        return;
    }
    const std::size_t udpLen = readU16Be(p + 4);
    if ((udpLen < kUdpHeaderLen) || (udpLen > len))
    {
        return;
    }
    out.payload    = p + kUdpHeaderLen;
    out.payloadLen = udpLen - kUdpHeaderLen;
    out.kind       = PacketKind::kUdp;
}

void decodeIpv4(const uint8_t* ip, std::size_t len, Datagram& out) noexcept
{
    if ((len < kIpv4MinLen) || ((ip[0] >> 4U) != 4U))
    {
        return;
    }
    const std::size_t headerLen = static_cast<std::size_t>(ip[0] & 0x0FU) * 4U;
    const std::size_t totalLen  = readU16Be(ip + 2);
    if ((headerLen < kIpv4MinLen) || (totalLen < headerLen) || (totalLen > len))
    {
        return;
    }
    out.sourceIpv4      = readU32Be(ip + 12);
    out.destinationIpv4 = readU32Be(ip + 16);

    // More fragments, or an offset: the ports are missing or not the whole story.
    if ((readU16Be(ip + 6) & 0x3FFFU) != 0U)
    {
        out.kind = PacketKind::kFragment;
        return;
    }
    const uint8_t protocol = ip[9];
    if ((protocol != kProtoUdp) && (protocol != kProtoTcp))
    {
        out.kind = PacketKind::kOtherIp;
        return;
    }
    decodePorts(ip + headerLen, totalLen - headerLen, protocol, out);
}

void decodeIpv6(const uint8_t* ip, std::size_t len, Datagram& out) noexcept
{
    if ((len < kIpv6HeaderLen) || ((ip[0] >> 4U) != 6U))
    {
        return;
    }
    std::size_t left = readU16Be(ip + 4);
    if (left > (len - kIpv6HeaderLen))
    {
        return;
    }
    const uint8_t* p    = ip + kIpv6HeaderLen;
    uint8_t        next = ip[6];

    for (std::size_t i = 0U; i < kMaxIpv6Headers; ++i)
    {
        if ((next == kProtoUdp) || (next == kProtoTcp))
        {
            decodePorts(p, left, next, out);
            if (out.kind != PacketKind::kMalformed)
            {
                out.kind = PacketKind::kIpv6Ports;
            }
            return;
        }
        if (next == kProtoFragment)
        {
            out.kind = PacketKind::kFragment;
            return;
        }
        if ((next != kProtoHopByHop) && (next != kProtoRouting) && (next != kProtoDestOpts))
        {
            out.kind = PacketKind::kOtherIp;
            return;
        }
        if (left < 8U)
        {
            return;
        }
        const std::size_t extLen = (static_cast<std::size_t>(p[1]) + 1U) * 8U;
        if (extLen > left)
        {
            return;
        }
        next = p[0];
        p += extLen;
        left -= extLen;
    }
}

} // namespace

Datagram EthernetDecoder::decode(const uint8_t* frame, std::size_t len) noexcept
{
    Datagram out{};
    out.kind = PacketKind::kMalformed;
    if ((frame == nullptr) || (len < (kMacAddressesLen + kEtherTypeLen)))
    {
        return out;
    }

    std::size_t offset    = kMacAddressesLen;
    uint16_t    etherType = readU16Be(frame + offset);
    for (std::size_t i = 0U; (etherType == kTypeVlan) || (etherType == kTypeQinQ); ++i)
    {
        offset += kVlanTagLen;
        if ((i == kMaxVlanTags) || (len < (offset + kEtherTypeLen)))
        {
            return out;
        }
        etherType = readU16Be(frame + offset);
    }
    offset += kEtherTypeLen;

    if (etherType == kTypeIpv4)
    {
        decodeIpv4(frame + offset, len - offset, out);
    }
    else if (etherType == kTypeIpv6)
    {
        decodeIpv6(frame + offset, len - offset, out);
    }
    else
    {
        out.kind = PacketKind::kNotIp;
    }
    return out;
}

} // namespace idps
} // namespace norxs
