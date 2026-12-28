// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        FrameInspector.cpp
 * @brief       Path of a frame from the decoder to the verdict.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, ISO/SAE 21434
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "FrameInspector.hpp"

#include <algorithm>

namespace norxs {
namespace idps {

namespace {

bool isSomeIpPort(const Datagram& d) noexcept
{
    return std::any_of(kSomeIpPorts.begin(), kSomeIpPorts.end(), [&d](uint16_t port) {
        return (d.sourcePort == port) || (d.destinationPort == port);
    });
}

} // namespace

FrameInspector::FrameInspector(LogWriteFn logWrite, bool logPass) noexcept
    : m_actions(logWrite, logPass)
{
}

bool FrameInspector::report(const EvalResult& result, const SomeIpHeader& hdr, uint32_t sourceIpv4,
                            uint32_t nowMs) noexcept
{
    ++m_stats.byReason[static_cast<std::size_t>(result.reason)];
    const bool drop = m_actions.process(result, hdr, sourceIpv4, nowMs);
    if (drop)
    {
        ++m_stats.violations;
    }
    return !drop;
}

bool FrameInspector::inspectDatagram(const Datagram& datagram, uint32_t nowMs) noexcept
{
    const uint8_t* p    = datagram.payload;
    std::size_t    left = datagram.payloadLen;

    // One datagram may hold several messages. Every byte has to belong to one of them,
    // otherwise something could travel behind an accepted message.
    do
    {
        const ParseResult parsed = SomeIpDissector::parse(p, left);
        if (!parsed.ok)
        {
            return report(violation(ViolationReason::kMalformedFrame), parsed.header,
                          datagram.sourceIpv4, nowMs);
        }
        ++m_stats.someIpMessages;
        if (!report(m_rules.evaluate(parsed.header, datagram.sourceIpv4), parsed.header,
                    datagram.sourceIpv4, nowMs))
        {
            return false;
        }
        p += parsed.messageLen;
        left -= parsed.messageLen;
    } while (left > 0U);
    return true;
}

bool FrameInspector::inspect(const uint8_t* frame, std::size_t len, std::size_t wireLen,
                             uint32_t nowMs) noexcept
{
    ++m_stats.frames;

    if (len < wireLen)
    {
        return report(violation(ViolationReason::kNotInspectable), SomeIpHeader{}, 0U, nowMs);
    }

    const Datagram d = EthernetDecoder::decode(frame, len);
    switch (d.kind)
    {
        case PacketKind::kNotIp:
        case PacketKind::kOtherIp:
            return true;

        case PacketKind::kUdp:
            if (!isSomeIpPort(d))
            {
                return true;
            }
            ++m_stats.someIpFrames;
            return inspectDatagram(d, nowMs);

        case PacketKind::kTcp:
        case PacketKind::kIpv6Ports:
            if (!isSomeIpPort(d))
            {
                return true;
            }
            ++m_stats.someIpFrames;
            return report(violation(ViolationReason::kNotInspectable), SomeIpHeader{}, d.sourceIpv4, nowMs);

        case PacketKind::kFragment:
            return report(violation(ViolationReason::kNotInspectable), SomeIpHeader{}, d.sourceIpv4, nowMs);

        case PacketKind::kMalformed:
        default:
            return report(violation(ViolationReason::kMalformedFrame), SomeIpHeader{}, d.sourceIpv4, nowMs);
    }
}

void FrameInspector::tickSecond() noexcept
{
    m_rules.tickSecond();
    m_actions.tickSecond();
}

} // namespace idps
} // namespace norxs
