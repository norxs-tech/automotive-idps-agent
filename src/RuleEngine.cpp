// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        RuleEngine.cpp
 * @brief       Evaluation of the policy tables. The number of steps for one message is fixed
 *              by the size of the tables and the length of the message.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, ISO/SAE 21434
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "RuleEngine.hpp"

namespace norxs {
namespace idps {

namespace {

template <typename Rule>
bool matches(const Rule& rule, const SomeIpHeader& hdr) noexcept
{
    return (rule.serviceId == hdr.serviceId) && (rule.methodId == hdr.methodId);
}

bool isRequest(SomeIpMsgType type) noexcept
{
    return (type == SomeIpMsgType::kRequest) || (type == SomeIpMsgType::kRequestNoReturn) ||
           (type == SomeIpMsgType::kTpRequest) || (type == SomeIpMsgType::kTpRequestNoReturn);
}

bool isResponse(SomeIpMsgType type) noexcept
{
    return (type == SomeIpMsgType::kResponse) || (type == SomeIpMsgType::kError) ||
           (type == SomeIpMsgType::kTpResponse) || (type == SomeIpMsgType::kTpError);
}

bool isSegment(SomeIpMsgType type) noexcept
{
    return (static_cast<uint8_t>(type) & 0x20U) != 0U;
}

/// @return true if the new count is above the limit. The count stops at its maximum.
bool countAbove(uint32_t& count, uint32_t limit) noexcept
{
    if (count < UINT32_MAX)
    {
        ++count;
    }
    return count > limit;
}

} // namespace

EvalResult RuleEngine::evaluate(const SomeIpHeader& hdr, uint32_t sourceIpv4) noexcept
{
    if (hdr.serviceId == kSomeIpSdServiceId)
    {
        return countAbove(m_sdCount, kSdMessagesPerSec) ? violation(ViolationReason::kSomeIpSdFlood)
                                                        : pass();
    }

    const bool request = isRequest(hdr.msgType);
    for (const CallerRestrictionRule& rule : kCallerRestrictionRules)
    {
        if (matches(rule, hdr))
        {
            const bool fromClient =
                request && (sourceIpv4 == rule.clientIpv4) && (hdr.clientId == rule.clientId);
            const bool fromServer = isResponse(hdr.msgType) && (sourceIpv4 == rule.serverIpv4);
            if ((!fromClient) && (!fromServer))
            {
                return violation(ViolationReason::kUnauthorisedCaller);
            }
        }
    }

    if (!request)
    {
        return pass();
    }

    for (std::size_t i = 0U; i < kE2eRules.size(); ++i)
    {
        if (matches(kE2eRules[i], hdr) && (!checkE2e(i, hdr)))
        {
            return violation(ViolationReason::kE2eViolation);
        }
    }

    for (std::size_t i = 0U; i < kRateLimitRules.size(); ++i)
    {
        if (matches(kRateLimitRules[i], hdr) &&
            countAbove(m_rateCounts[i], kRateLimitRules[i].maxRequestsPerSec))
        {
            return violation(ViolationReason::kRateLimitExceeded);
        }
    }
    return pass();
}

bool RuleEngine::checkE2e(std::size_t index, const SomeIpHeader& hdr) noexcept
{
    // The header protects the whole message. A segment of it cannot be checked, and the
    // methods with an E2E rule fit into one datagram.
    if (isSegment(hdr.msgType))
    {
        return false;
    }
    const E2eRule&    rule    = kE2eRules[index];
    E2eTracker&       tracker = m_e2e[index];
    const E2eP4Status status  = e2eP4Check(hdr.protectedPtr, hdr.length, kE2eP4SomeIpOffset, rule.dataId,
                                           rule.maxDeltaCounter, tracker.state);
    const bool accepted = (status == E2eP4Status::kOk) || (status == E2eP4Status::kOkSomeLost);
    tracker.acceptedInWindow = tracker.acceptedInWindow || accepted;
    return accepted;
}

void RuleEngine::tickSecond() noexcept
{
    m_rateCounts.fill(0U);
    m_sdCount = 0U;
    for (E2eTracker& tracker : m_e2e)
    {
        if (!tracker.acceptedInWindow)
        {
            tracker.state.valid = false;
        }
        tracker.acceptedInWindow = false;
    }
}

} // namespace idps
} // namespace norxs
