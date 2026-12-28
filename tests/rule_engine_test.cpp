// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        rule_engine_test.cpp
 * @brief       Tests of the policy evaluation.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "RuleEngine.hpp"
#include "private_member.hpp"
#include "test_frames.hpp"

#include <gtest/gtest.h>

using namespace norxs::idps;

struct ServiceDiscoveryCount
{
    using Type = uint32_t RuleEngine::*;
    friend Type memberOf(ServiceDiscoveryCount) noexcept;
};
template struct ExposeMember<ServiceDiscoveryCount, &RuleEngine::m_sdCount>;

namespace {

ViolationReason evaluate(RuleEngine& rules, const test::Bytes& message, uint32_t source)
{
    const ParseResult r = SomeIpDissector::parse(message.data(), message.size());
    EXPECT_TRUE(r.ok);
    const EvalResult e = rules.evaluate(r.header, source);
    EXPECT_EQ(e.action == ActionType::kPass, e.reason == ViolationReason::kNone);
    return e.reason;
}

} // namespace

TEST(RuleEngine, RestrictedMethodNeedsClientIdAndAddress)
{
    RuleEngine    rules;
    test::Message m = test::chargeCurrent();
    EXPECT_EQ(evaluate(rules, m.bytes(), kVcuIpv4), ViolationReason::kNone);
    EXPECT_EQ(evaluate(rules, m.bytes(), kInverterIpv4), ViolationReason::kUnauthorisedCaller);
    m.client = 0x0099U;
    EXPECT_EQ(evaluate(rules, m.bytes(), kVcuIpv4), ViolationReason::kUnauthorisedCaller);
}

TEST(RuleEngine, ResponsesComeFromTheServer)
{
    RuleEngine    rules;
    test::Message m = test::chargeCurrent();
    for (const uint8_t type : test::Bytes{0x80U, 0x81U, 0xA0U, 0xA1U})
    {
        m.type = type;
        EXPECT_EQ(evaluate(rules, m.bytes(), kBmsIpv4), ViolationReason::kNone);
        EXPECT_EQ(evaluate(rules, m.bytes(), kVcuIpv4), ViolationReason::kUnauthorisedCaller);
    }
    for (const uint8_t type : test::Bytes{0x00U, 0x01U, 0x20U, 0x21U})
    {
        m.type = type;
        EXPECT_EQ(evaluate(rules, m.bytes(), kBmsIpv4), ViolationReason::kUnauthorisedCaller);
        EXPECT_EQ(evaluate(rules, m.bytes(), kVcuIpv4), ViolationReason::kNone);
    }
}

TEST(RuleEngine, NotificationWithARestrictedMethodIsAViolation)
{
    RuleEngine    rules;
    test::Message m = test::chargeCurrent();
    m.type          = 0x02U;
    EXPECT_EQ(evaluate(rules, m.bytes(), kVcuIpv4), ViolationReason::kUnauthorisedCaller);
    EXPECT_EQ(evaluate(rules, m.bytes(), kBmsIpv4), ViolationReason::kUnauthorisedCaller);
}

TEST(RuleEngine, OtherMethodsAndServicesAreNotRestricted)
{
    RuleEngine    rules;
    test::Message m = test::chargeCurrent();
    m.method        = 0x002BU;
    EXPECT_EQ(evaluate(rules, m.bytes(), 1U), ViolationReason::kNone);
    m         = test::chargeCurrent();
    m.service = 0x3000U;
    EXPECT_EQ(evaluate(rules, m.bytes(), 1U), ViolationReason::kNone);
}

TEST(RuleEngine, TorqueRequestNeedsAValidE2eHeader)
{
    RuleEngine rules;
    EXPECT_EQ(evaluate(rules, test::torqueRequest(1U), kVcuIpv4), ViolationReason::kNone);
    EXPECT_EQ(evaluate(rules, test::torqueRequest(1U), kVcuIpv4), ViolationReason::kE2eViolation); // Repeated
    EXPECT_EQ(evaluate(rules, test::torqueRequest(6U), kVcuIpv4), ViolationReason::kNone);         // Four lost
    EXPECT_EQ(evaluate(rules, test::torqueRequest(12U), kVcuIpv4), ViolationReason::kE2eViolation);

    test::Bytes changed = test::torqueRequest(7U);
    changed.back()      = 0x7FU;
    EXPECT_EQ(evaluate(rules, changed, kVcuIpv4), ViolationReason::kE2eViolation);

    test::Message without;
    without.service = kServiceIdInverter;
    without.method  = kMethodIdTorqueRequest;
    EXPECT_EQ(evaluate(rules, without.bytes(), kVcuIpv4), ViolationReason::kE2eViolation);
    EXPECT_EQ(evaluate(rules, test::torqueRequest(7U), kVcuIpv4), ViolationReason::kNone);
}

TEST(RuleEngine, SegmentOfAProtectedMessageIsAViolation)
{
    RuleEngine  rules;
    test::Bytes b = test::torqueRequest(1U);
    b[14]         = 0x21U;
    (void)e2eP4Protect(&b[8], b.size() - 8U, kE2eP4SomeIpOffset, 0x10020010U, 1U);
    EXPECT_EQ(evaluate(rules, b, kVcuIpv4), ViolationReason::kE2eViolation);
}

TEST(RuleEngine, ResponseOfTheInverterNeedsNoE2eHeader)
{
    RuleEngine    rules;
    test::Message m;
    m.service = kServiceIdInverter;
    m.method  = kMethodIdTorqueRequest;
    m.type    = 0x80U;
    for (uint32_t i = 0U; i < 2000U; ++i) // And does not count as a request
    {
        ASSERT_EQ(evaluate(rules, m.bytes(), kInverterIpv4), ViolationReason::kNone);
    }
}

TEST(RuleEngine, RestartedSenderIsAcceptedAfterASilentWindow)
{
    RuleEngine rules;
    EXPECT_EQ(evaluate(rules, test::torqueRequest(500U), kVcuIpv4), ViolationReason::kNone);
    rules.tickSecond();
    EXPECT_EQ(evaluate(rules, test::torqueRequest(0U), kVcuIpv4), ViolationReason::kE2eViolation);
    rules.tickSecond(); // Nothing was accepted in this window
    EXPECT_EQ(evaluate(rules, test::torqueRequest(1U), kVcuIpv4), ViolationReason::kNone);
}

TEST(RuleEngine, AForgedRequestDoesNotOpenTheWayForARepetition)
{
    RuleEngine rules;
    EXPECT_EQ(evaluate(rules, test::torqueRequest(5U), kVcuIpv4), ViolationReason::kNone);
    test::Bytes forged = test::torqueRequest(6U);
    forged.back()      = 0x7FU;
    EXPECT_EQ(evaluate(rules, forged, kVcuIpv4), ViolationReason::kE2eViolation);
    rules.tickSecond(); // One request was accepted in this window, so the counter is kept
    EXPECT_EQ(evaluate(rules, test::torqueRequest(5U), kVcuIpv4), ViolationReason::kE2eViolation);
}

TEST(RuleEngine, RequestsAboveTheLimitAreViolations)
{
    RuleEngine     rules;
    const uint32_t limit   = kRateLimitRules[0].maxRequestsPerSec;
    uint16_t       counter = 0U;
    for (uint32_t i = 0U; i < limit; ++i)
    {
        ASSERT_EQ(evaluate(rules, test::torqueRequest(counter++), kVcuIpv4), ViolationReason::kNone) << i;
    }
    EXPECT_EQ(evaluate(rules, test::torqueRequest(counter++), kVcuIpv4), ViolationReason::kRateLimitExceeded);
    rules.tickSecond();
    EXPECT_EQ(evaluate(rules, test::torqueRequest(counter++), kVcuIpv4), ViolationReason::kNone);
}

TEST(RuleEngine, ForeignRequestsDoNotUseUpTheLimit)
{
    RuleEngine rules;
    for (uint32_t i = 0U; i < 5000U; ++i)
    {
        ASSERT_EQ(evaluate(rules, test::torqueRequest(9U), kBmsIpv4), ViolationReason::kUnauthorisedCaller);
    }
    EXPECT_EQ(evaluate(rules, test::torqueRequest(1U), kVcuIpv4), ViolationReason::kNone);
}

TEST(RuleEngine, OtherRequestsDoNotUseUpTheLimit)
{
    RuleEngine rules;
    for (uint32_t i = 0U; i <= kRateLimitRules[0].maxRequestsPerSec; ++i)
    {
        ASSERT_EQ(evaluate(rules, test::chargeCurrent().bytes(), kVcuIpv4), ViolationReason::kNone);
    }
    EXPECT_EQ(evaluate(rules, test::torqueRequest(1U), kVcuIpv4), ViolationReason::kNone);
}

TEST(RuleEngine, ServiceDiscoveryFlood)
{
    RuleEngine    rules;
    test::Message m;
    m.service = kSomeIpSdServiceId;
    m.method  = 0x8100U;
    m.type    = 0x02U;
    for (uint32_t i = 0U; i < kSdMessagesPerSec; ++i)
    {
        ASSERT_EQ(evaluate(rules, m.bytes(), i), ViolationReason::kNone);
    }
    EXPECT_EQ(evaluate(rules, m.bytes(), 0U), ViolationReason::kSomeIpSdFlood);
    rules.tickSecond();
    EXPECT_EQ(evaluate(rules, m.bytes(), 0U), ViolationReason::kNone);
}

TEST(RuleEngine, ALongFloodDoesNotStartAgainAtZero)
{
    RuleEngine    rules;
    test::Message m;
    m.service = kSomeIpSdServiceId;
    m.method  = 0x8100U;
    m.type    = 0x02U;

    rules.*memberOf(ServiceDiscoveryCount{}) = UINT32_MAX - 1U;
    for (uint32_t i = 0U; i < 3U; ++i)
    {
        EXPECT_EQ(evaluate(rules, m.bytes(), i), ViolationReason::kSomeIpSdFlood);
    }
    rules.tickSecond();
    EXPECT_EQ(evaluate(rules, m.bytes(), 0U), ViolationReason::kNone);
}
