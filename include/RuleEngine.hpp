// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        RuleEngine.hpp
 * @brief       Compares a SOME/IP message with the policy. The first rule that is violated
 *              gives the verdict.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, ISO/SAE 21434
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_RULE_ENGINE_HPP
#define NORXS_RULE_ENGINE_HPP

#include "E2eProfile4.hpp"
#include "EvPowertrainPolicy.hpp"
#include "SomeIpDissector.hpp"

#include <array>
#include <cstdint>

namespace norxs {
namespace idps {

enum class ActionType : uint8_t
{
    kPass         = 0U,
    kDropAndAlert = 1U
};

enum class ViolationReason : uint8_t
{
    kNone               = 0U,
    kUnauthorisedCaller = 1U, ///< Sender, client ID or message type not allowed
    kRateLimitExceeded  = 2U,
    kSomeIpSdFlood      = 3U,
    kMalformedFrame     = 4U, ///< Headers contradict each other
    kE2eViolation       = 5U, ///< E2E header wrong, repeated or out of sequence
    kNotInspectable     = 6U  ///< Fragment, truncated frame, TCP or IPv6 on a SOME/IP port
};

static constexpr std::size_t kViolationReasonCount = 7U;

struct EvalResult
{
    ActionType      action;
    ViolationReason reason; ///< kNone if action is kPass
};

constexpr EvalResult pass() noexcept
{
    return {ActionType::kPass, ViolationReason::kNone};
}

constexpr EvalResult violation(ViolationReason reason) noexcept
{
    return {ActionType::kDropAndAlert, reason};
}

/// For one thread. Counts per window of one second.
class RuleEngine
{
public:
    RuleEngine() noexcept = default;

    /**
     * @brief Order of the rules:
     *          1. number of service discovery messages
     *          2. sender of a restricted method
     *          3. E2E header of a protected method
     *          4. number of requests
     *        Only messages of the permitted sender count for rule 4, so that others
     *        cannot use up its share.
     *
     * @param hdr         Header with ok == true from SomeIpDissector::parse().
     * @param sourceIpv4  Source address of the IP packet, host byte order.
     */
    EvalResult evaluate(const SomeIpHeader& hdr, uint32_t sourceIpv4) noexcept;

    /**
     * @brief Start a new window. Call it once per second.
     *
     *        The counter reference of an E2E rule expires if the last window had no
     *        accepted message. A sender that has been restarted is accepted again after
     *        two seconds at most.
     */
    void tickSecond() noexcept;

private:
    struct E2eTracker
    {
        E2eP4State state;
        bool       acceptedInWindow;
    };

    bool checkE2e(std::size_t index, const SomeIpHeader& hdr) noexcept;

    std::array<uint32_t, kRateLimitRules.size()> m_rateCounts{};
    std::array<E2eTracker, kE2eRules.size()>     m_e2e{};
    uint32_t                                     m_sdCount{0U};

    RuleEngine(const RuleEngine&)            = delete;
    RuleEngine& operator=(const RuleEngine&) = delete;
};

} // namespace idps
} // namespace norxs

#endif // NORXS_RULE_ENGINE_HPP
