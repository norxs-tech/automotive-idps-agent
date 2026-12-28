// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        ethernet_decoder_test.cpp
 * @brief       Tests of the Ethernet, VLAN, IP, UDP and TCP decoder.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "EthernetDecoder.hpp"
#include "test_frames.hpp"

#include <gtest/gtest.h>

using namespace norxs::idps;

namespace {

/// The frame ends with this function: only the value of the payload pointer may be compared.
Datagram decode(const test::Bytes& f)
{
    const test::Exact frame(f);
    return EthernetDecoder::decode(frame.data(), frame.size());
}

test::Bytes udp6(uint16_t length = 12U)
{
    test::Bytes u(12U, 0U);
    writeU16Be(&u[0], 50000U);
    writeU16Be(&u[2], 30501U);
    writeU16Be(&u[4], length);
    return u;
}

} // namespace

TEST(EthernetDecoder, UdpOverIpv4)
{
    test::Frame f;
    f.payload           = {0xAAU, 0xBBU};
    const test::Bytes b = f.bytes();
    const Datagram    d = EthernetDecoder::decode(b.data(), b.size());
    EXPECT_EQ(d.kind, PacketKind::kUdp);
    EXPECT_EQ(d.sourceIpv4, kVcuIpv4);
    EXPECT_EQ(d.destinationIpv4, kInverterIpv4);
    EXPECT_EQ(d.sourcePort, 50000U);
    EXPECT_EQ(d.destinationPort, 30501U);
    ASSERT_EQ(d.payloadLen, 2U);
    EXPECT_EQ(d.payload, b.data() + b.size() - 2);
}

TEST(EthernetDecoder, PaddingOfShortFramesIsNoPayload)
{
    test::Frame f;
    f.payload     = {0xAAU};
    test::Bytes b = f.bytes();
    b.resize(60U, 0U);
    const Datagram d = decode(b);
    EXPECT_EQ(d.kind, PacketKind::kUdp);
    EXPECT_EQ(d.payloadLen, 1U);
}

TEST(EthernetDecoder, VlanTags)
{
    test::Frame f;
    f.vlan = {0x81U, 0x00U, 0x60U, 0x0AU};
    EXPECT_EQ(decode(f.bytes()).kind, PacketKind::kUdp);
    f.vlan = {0x88U, 0xA8U, 0x00U, 0x0AU, 0x81U, 0x00U, 0x00U, 0x0BU};
    EXPECT_EQ(decode(f.bytes()).kind, PacketKind::kUdp);
    test::append(f.vlan, {0x81U, 0x00U, 0x00U, 0x0CU});
    EXPECT_EQ(decode(f.bytes()).kind, PacketKind::kMalformed); // More than two tags

    test::Bytes cut = test::Frame::macs();
    test::append(cut, {0x81U, 0x00U, 0x00U, 0x0AU, 0x08U});
    EXPECT_EQ(decode(cut).kind, PacketKind::kMalformed);
}

TEST(EthernetDecoder, Ipv4Options)
{
    test::Frame f;
    f.ipOptions.assign(8U, 1U);
    f.payload        = {1U, 2U, 3U};
    const Datagram d = decode(f.bytes());
    EXPECT_EQ(d.kind, PacketKind::kUdp);
    EXPECT_EQ(d.destinationPort, 30501U);
    EXPECT_EQ(d.payloadLen, 3U);
}

TEST(EthernetDecoder, FragmentsAreNamed)
{
    test::Frame f;
    f.fragment = 0x2000U; // More fragments
    EXPECT_EQ(decode(f.bytes()).kind, PacketKind::kFragment);
    f.fragment = 0x0001U; // Offset
    EXPECT_EQ(decode(f.bytes()).kind, PacketKind::kFragment);
    f.fragment = 0x4000U; // Do not fragment
    EXPECT_EQ(decode(f.bytes()).kind, PacketKind::kUdp);
    f.fragment = 0x2000U;
    EXPECT_EQ(decode(f.bytes()).sourceIpv4, kVcuIpv4);
}

TEST(EthernetDecoder, OtherProtocols)
{
    test::Frame f;
    f.protocol = 1U;
    EXPECT_EQ(decode(f.bytes()).kind, PacketKind::kOtherIp);
    f.protocol = 6U;
    f.payload  = {1U};
    const Datagram d = decode(f.bytes());
    EXPECT_EQ(d.kind, PacketKind::kTcp);
    EXPECT_EQ(d.destinationPort, 30501U);
    EXPECT_EQ(d.payload, nullptr);

    test::Bytes arp = test::Frame::macs();
    test::append(arp, {0x08U, 0x06U});
    arp.resize(60U, 0U);
    EXPECT_EQ(decode(arp).kind, PacketKind::kNotIp);
}

TEST(EthernetDecoder, AShortTcpHeaderIsMalformed)
{
    test::Frame f;
    f.protocol    = 6U;
    test::Bytes b = f.bytes();
    EXPECT_EQ(decode(b).kind, PacketKind::kTcp);
    writeU16Be(&b[16], 39U); // The packet ends after 19 of the 20 bytes
    EXPECT_EQ(decode(b).kind, PacketKind::kMalformed);
}

TEST(EthernetDecoder, EveryCutFrameIsMalformed)
{
    test::Frame f;
    f.payload             = {1U, 2U, 3U, 4U};
    const test::Bytes udp = f.bytes();
    for (std::size_t len = 0U; len < udp.size(); ++len)
    {
        const test::Bytes cut(udp.begin(), udp.begin() + static_cast<std::ptrdiff_t>(len));
        EXPECT_EQ(decode(cut).kind, PacketKind::kMalformed) << len;
    }
    EXPECT_EQ(EthernetDecoder::decode(nullptr, 60U).kind, PacketKind::kMalformed);
}

TEST(EthernetDecoder, ContradictionsInTheLengthFields)
{
    test::Frame f;
    f.payload              = {1U, 2U, 3U, 4U};
    const test::Bytes good = f.bytes();
    const auto        with = [&good](std::size_t pos, uint8_t value) {
        test::Bytes b = good;
        b[pos]        = value;
        return decode(b).kind;
    };
    EXPECT_EQ(with(14U, 0x55U), PacketKind::kMalformed); // IP version
    EXPECT_EQ(with(14U, 0x44U), PacketKind::kMalformed); // Header shorter than 20 bytes
    EXPECT_EQ(with(14U, 0x4FU), PacketKind::kMalformed); // Header longer than the packet
    EXPECT_EQ(with(17U, 19U), PacketKind::kMalformed);   // Packet shorter than its header
    EXPECT_EQ(with(17U, 27U), PacketKind::kMalformed);   // No room for the UDP header
    EXPECT_EQ(with(17U, 33U), PacketKind::kMalformed);   // Packet longer than the frame
    EXPECT_EQ(with(39U, 7U), PacketKind::kMalformed);    // UDP length below its header
    EXPECT_EQ(with(39U, 13U), PacketKind::kMalformed);   // UDP length behind the packet
    EXPECT_EQ(with(39U, 12U), PacketKind::kUdp);
}

TEST(EthernetDecoder, AddressesAreNotReadAsPorts)
{
    // With a header of 16 bytes the destination address would be taken for the ports and
    // the source port, 12 here, for the length of the datagram.
    test::Frame f;
    f.sourcePort  = 12U;
    f.payload     = {1U, 2U, 3U, 4U};
    test::Bytes b = f.bytes();
    b[14]         = 0x44U;
    EXPECT_EQ(decode(b).kind, PacketKind::kMalformed);
}

TEST(EthernetDecoder, Ipv6GivesThePorts)
{
    const Datagram d = decode(test::ipv6Frame(17U, udp6()));
    EXPECT_EQ(d.kind, PacketKind::kIpv6Ports);
    EXPECT_EQ(d.destinationPort, 30501U);

    test::Bytes tcp(20U, 0U);
    writeU16Be(&tcp[2], 30501U);
    EXPECT_EQ(decode(test::ipv6Frame(6U, tcp)).kind, PacketKind::kIpv6Ports);
    EXPECT_EQ(decode(test::ipv6Frame(58U, {1U, 2U})).kind, PacketKind::kOtherIp); // ICMPv6
}

TEST(EthernetDecoder, Ipv6ExtensionHeaders)
{
    test::Bytes rest = {60U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};                 // Hop-by-hop, 8 bytes
    test::append(rest, {43U, 1U, 0U, 0U, 0U, 0U, 0U, 0U});               // Destination options, 16 bytes
    test::append(rest, test::Bytes(8U, 0U));
    test::append(rest, {17U, 0U, 0U, 0U, 0U, 0U, 0U, 0U});               // Routing
    test::append(rest, udp6());
    const Datagram d = decode(test::ipv6Frame(0U, rest));
    EXPECT_EQ(d.kind, PacketKind::kIpv6Ports);
    EXPECT_EQ(d.destinationPort, 30501U);

    EXPECT_EQ(decode(test::ipv6Frame(44U, test::Bytes(16U, 0U))).kind, PacketKind::kFragment);

    test::Bytes five; // The ports are in the fifth header, four are followed
    for (const uint8_t next : test::Bytes{60U, 60U, 60U, 17U})
    {
        test::append(five, {next, 0U, 0U, 0U, 0U, 0U, 0U, 0U});
    }
    test::append(five, udp6());
    EXPECT_EQ(decode(test::ipv6Frame(60U, five)).kind, PacketKind::kMalformed);
}

TEST(EthernetDecoder, MalformedIpv6)
{
    const test::Bytes good = test::ipv6Frame(17U, udp6());
    test::Bytes       b    = good;
    b[14] = 0x40U;
    EXPECT_EQ(decode(b).kind, PacketKind::kMalformed); // Version
    b = good;
    b[19] = 13U;
    EXPECT_EQ(decode(b).kind, PacketKind::kMalformed); // Payload behind the frame
    b.assign(good.begin(), good.begin() + 53);
    EXPECT_EQ(decode(b).kind, PacketKind::kMalformed); // Cut in the fixed header
    EXPECT_EQ(decode(test::ipv6Frame(17U, udp6(13U))).kind, PacketKind::kMalformed);
    EXPECT_EQ(decode(test::ipv6Frame(0U, {17U, 0U, 0U})).kind, PacketKind::kMalformed);
    EXPECT_EQ(decode(test::ipv6Frame(0U, {})).kind, PacketKind::kMalformed); // Nothing left
    EXPECT_EQ(decode(test::ipv6Frame(0U, {17U, 1U, 0U, 0U, 0U, 0U, 0U, 0U})).kind, PacketKind::kMalformed);
}
