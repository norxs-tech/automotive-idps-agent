// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        EvPowertrainPolicy.hpp
 * @brief       Example policy for the powertrain zone of an electric vehicle: who may use a
 *              method, how often, and which messages carry an E2E header. The tables are
 *              constants of the program. All identifiers and addresses are examples; the
 *              addresses come from the documentation range of RFC 5737.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, ISO/SAE 21434
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_EV_POWERTRAIN_POLICY_HPP
#define NORXS_EV_POWERTRAIN_POLICY_HPP

#include <array>
#include <cstddef>
#include <cstdint>

namespace norxs {
namespace idps {

constexpr uint32_t ipv4(uint8_t a, uint8_t b, uint8_t c, uint8_t d) noexcept
{
    return (static_cast<uint32_t>(a) << 24U) | (static_cast<uint32_t>(b) << 16U) |
           (static_cast<uint32_t>(c) << 8U) | static_cast<uint32_t>(d);
}

// ─── Participants ────────────────────────────────────────────────────────────

static constexpr uint16_t kClientIdVcu  = 0x0055U;
static constexpr uint32_t kVcuIpv4      = ipv4(192U, 0U, 2U, 10U);
static constexpr uint32_t kBmsIpv4      = ipv4(192U, 0U, 2U, 20U);
static constexpr uint32_t kInverterIpv4 = ipv4(192U, 0U, 2U, 30U);

// ─── Services ────────────────────────────────────────────────────────────────

static constexpr uint16_t kServiceIdBms                = 0x1001U;
static constexpr uint16_t kMethodIdSetMaxChargeCurrent = 0x002AU;
static constexpr uint16_t kServiceIdInverter           = 0x1002U;
static constexpr uint16_t kMethodIdTorqueRequest       = 0x0010U;

// ─── UDP ports that carry SOME/IP ────────────────────────────────────────────

/**
 * Datagrams from or to one of these ports are inspected. The network uses SOME/IP over
 * UDP and IPv4 only, so TCP, IPv6 or a fragment on these ports is a violation.
 */
static constexpr std::array<uint16_t, 2U> kSomeIpPorts{{
    30490U, // Service discovery
    30501U  // Services of the powertrain zone
}};

// ─── Who may use a method ────────────────────────────────────────────────────

/**
 * Requests have to come from the client with its address and its client ID, responses and
 * errors from the server. Every other message with these identifiers is a violation. The
 * client ID alone is no proof, since the sender writes it into the message.
 */
struct CallerRestrictionRule
{
    uint16_t serviceId;
    uint16_t methodId;
    uint16_t clientId;
    uint32_t clientIpv4;
    uint32_t serverIpv4;
};

static constexpr std::array<CallerRestrictionRule, 2U> kCallerRestrictionRules{{
    {kServiceIdBms, kMethodIdSetMaxChargeCurrent, kClientIdVcu, kVcuIpv4, kBmsIpv4},
    {kServiceIdInverter, kMethodIdTorqueRequest, kClientIdVcu, kVcuIpv4, kInverterIpv4},
}};

// ─── How often a method may be requested ─────────────────────────────────────

struct RateLimitRule
{
    uint16_t serviceId;
    uint16_t methodId;
    uint32_t maxRequestsPerSec;
};

/// The controller of the example requests torque 1000 times per second. The limit leaves
/// ten percent for jitter at the borders of the window.
static constexpr std::array<RateLimitRule, 1U> kRateLimitRules{{
    {kServiceIdInverter, kMethodIdTorqueRequest, 1100U},
}};

// ─── Requests with an E2E Profile 4 header ───────────────────────────────────

struct E2eRule
{
    uint16_t serviceId;
    uint16_t methodId;
    uint32_t dataId;
    uint16_t maxDeltaCounter; ///< Largest accepted step of the counter
};

static constexpr std::array<E2eRule, 1U> kE2eRules{{
    {kServiceIdInverter, kMethodIdTorqueRequest, 0x10020010U, 5U},
}};

// ─── Service discovery ───────────────────────────────────────────────────────

/// Service discovery messages per second in the zone, all senders together.
static constexpr uint32_t kSdMessagesPerSec = 500U;

} // namespace idps
} // namespace norxs

#endif // NORXS_EV_POWERTRAIN_POLICY_HPP
