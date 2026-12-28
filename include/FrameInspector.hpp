// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        FrameInspector.hpp
 * @brief       Decides for one Ethernet frame whether it may pass. Joins the decoder, the
 *              rules and the alert log and uses no function of the operating system, so an
 *              integration can also call it from its own forwarding path.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, ISO/SAE 21434
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_FRAME_INSPECTOR_HPP
#define NORXS_FRAME_INSPECTOR_HPP

#include "ActionEngine.hpp"
#include "EthernetDecoder.hpp"
#include "RuleEngine.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace norxs {
namespace idps {

struct InspectorStats
{
    uint64_t frames;         ///< All frames
    uint64_t someIpFrames;   ///< Frames from or to a SOME/IP port
    uint64_t someIpMessages; ///< Messages that have been compared with the rules
    uint64_t violations;     ///< Frames with a violation
    std::array<uint64_t, kViolationReasonCount> byReason; ///< Index: ViolationReason, 0: accepted messages
};

class FrameInspector
{
public:
    /// See ActionEngine for the parameters.
    FrameInspector(LogWriteFn logWrite, bool logPass) noexcept;

    /**
     * @brief Inspect one frame. The first message with a violation decides for the frame.
     *
     *        Accepted: frames without IP, IP packets that have no SOME/IP port, and
     *        datagrams in which every message agrees with the policy.
     *        Violation: everything on a SOME/IP port that is not UDP over IPv4 or cannot
     *        be decoded to the last byte, every IP fragment, and frames with headers that
     *        contradict each other.
     *
     * @param frame    From the destination MAC address on, without the FCS.
     * @param len      Captured bytes.
     * @param wireLen  Length of the frame on the network. A frame with fewer captured
     *                 bytes cannot be judged and is a violation.
     * @param nowMs    Monotonic time.
     * @return true if the frame may pass.
     */
    bool inspect(const uint8_t* frame, std::size_t len, std::size_t wireLen, uint32_t nowMs) noexcept;

    /// Start a new window of the counting rules and write summaries. Once per second.
    void tickSecond() noexcept;

    const InspectorStats& stats() const noexcept { return m_stats; }
    const ActionEngine&   actions() const noexcept { return m_actions; }

private:
    bool inspectDatagram(const Datagram& datagram, uint32_t nowMs) noexcept;
    bool report(const EvalResult& result, const SomeIpHeader& hdr, uint32_t sourceIpv4,
                uint32_t nowMs) noexcept;

    RuleEngine     m_rules{};
    ActionEngine   m_actions;
    InspectorStats m_stats{};

    FrameInspector(const FrameInspector&)            = delete;
    FrameInspector& operator=(const FrameInspector&) = delete;
};

} // namespace idps
} // namespace norxs

#endif // NORXS_FRAME_INSPECTOR_HPP
