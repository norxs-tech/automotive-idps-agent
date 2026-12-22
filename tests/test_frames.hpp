// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        test_frames.hpp
 * @brief       Builds SOME/IP messages and Ethernet frames for the tests, the benchmark and
 *              the fuzz target.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_TEST_FRAMES_HPP
#define NORXS_TEST_FRAMES_HPP

#include "E2eProfile4.hpp"
#include "EvPowertrainPolicy.hpp"
#include "SomeIpDissector.hpp"
#include "Wire.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace test {

using Bytes = std::vector<uint8_t>;

inline void append(Bytes& to, const Bytes& from)
{
    to.insert(to.end(), from.begin(), from.end());
}

/// Memory of exactly the size of the data, so that AddressSanitizer sees every access
/// behind the end. A vector may have spare capacity.
class Exact
{
public:
    explicit Exact(const Bytes& b) : m_data(new uint8_t[b.size()]), m_len(b.size())
    {
        std::copy(b.begin(), b.end(), m_data.get());
    }
    const uint8_t* data() const { return m_data.get(); }
    std::size_t    size() const { return m_len; }

private:
    std::unique_ptr<uint8_t[]> m_data;
    std::size_t                m_len;
};

struct Message
{
    uint16_t service = 0x2000U;
    uint16_t method  = 0x0001U;
    uint16_t client  = norxs::idps::kClientIdVcu;
    uint8_t  type    = 0x00U;
    Bytes    payload{};

    Bytes bytes() const
    {
        Bytes b(16U, 0U);
        norxs::idps::writeU16Be(&b[0], service);
        norxs::idps::writeU16Be(&b[2], method);
        norxs::idps::writeU32Be(&b[4], static_cast<uint32_t>(8U + payload.size()));
        norxs::idps::writeU16Be(&b[8], client);
        norxs::idps::writeU16Be(&b[10], 0x0001U);
        b[12] = 1U;
        b[13] = 1U;
        b[14] = type;
        append(b, payload);
        return b;
    }
};

inline Message chargeCurrent()
{
    Message m;
    m.service = norxs::idps::kServiceIdBms;
    m.method  = norxs::idps::kMethodIdSetMaxChargeCurrent;
    m.payload = {0x00U, 0x64U};
    return m;
}

/// Torque request of the VCU with a valid E2E header.
inline Bytes torqueRequest(uint16_t counter)
{
    Message m;
    m.service = norxs::idps::kServiceIdInverter;
    m.method  = norxs::idps::kMethodIdTorqueRequest;
    m.type    = 0x01U;
    m.payload.assign(norxs::idps::kE2eP4HeaderLen + 4U, 0U);
    Bytes b = m.bytes();
    (void)norxs::idps::e2eP4Protect(&b[8], b.size() - 8U, norxs::idps::kE2eP4SomeIpOffset, 0x10020010U, counter);
    return b;
}

struct Frame
{
    uint32_t source      = norxs::idps::kVcuIpv4;
    uint32_t destination = norxs::idps::kInverterIpv4;
    uint16_t sourcePort  = 50000U;
    uint16_t destPort    = 30501U;
    uint8_t  protocol    = 17U;
    uint16_t fragment    = 0U;  ///< Flags and offset
    Bytes    vlan{};            ///< Tags with their EtherType
    Bytes    ipOptions{};       ///< Multiple of four bytes
    Bytes    payload{};         ///< Behind the UDP header, or behind 20 bytes of TCP header

    Bytes bytes() const
    {
        Bytes l4;
        if (protocol == 6U)
        {
            l4.assign(20U, 0U);
            l4[12] = 0x50U;
        }
        else
        {
            l4.assign(8U, 0U);
            norxs::idps::writeU16Be(&l4[4], static_cast<uint16_t>(8U + payload.size()));
        }
        norxs::idps::writeU16Be(&l4[0], sourcePort);
        norxs::idps::writeU16Be(&l4[2], destPort);
        append(l4, payload);

        Bytes ip(20U, 0U);
        append(ip, ipOptions);
        ip[0] = static_cast<uint8_t>(0x40U | (ip.size() / 4U));
        norxs::idps::writeU16Be(&ip[2], static_cast<uint16_t>(ip.size() + l4.size()));
        norxs::idps::writeU16Be(&ip[6], fragment);
        ip[8] = 64U;
        ip[9] = protocol;
        norxs::idps::writeU32Be(&ip[12], source);
        norxs::idps::writeU32Be(&ip[16], destination);

        Bytes f;
        f.reserve(1600U);
        append(f, macs());
        append(f, vlan);
        append(f, {0x08U, 0x00U});
        append(f, ip);
        append(f, l4);
        return f;
    }

    static Bytes macs() { return {0x02U, 0U, 0U, 0U, 0U, 2U, 0x02U, 0U, 0U, 0U, 0U, 1U}; }
};

/// IPv6 frame. next is the first header behind the fixed one, rest everything behind it.
inline Bytes ipv6Frame(uint8_t next, const Bytes& rest)
{
    Bytes f = Frame::macs();
    append(f, {0x86U, 0xDDU});
    Bytes ip(40U, 0U);
    ip[0] = 0x60U;
    norxs::idps::writeU16Be(&ip[4], static_cast<uint16_t>(rest.size()));
    ip[6] = next;
    ip[7] = 64U;
    append(f, ip);
    append(f, rest);
    return f;
}

} // namespace test

#endif // NORXS_TEST_FRAMES_HPP
