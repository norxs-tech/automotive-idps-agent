// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        action_engine_test.cpp
 * @brief       Tests of the alert records and the log messages.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "ActionEngine.hpp"
#include "test_frames.hpp"

#include "private_member.hpp"

#include <gtest/gtest.h>
#include <string>
#include <vector>

using namespace norxs::idps;

struct Overwritten
{
    using Type = uint32_t ActionEngine::*;
    friend Type memberOf(Overwritten) noexcept;
};
template struct ExposeMember<Overwritten, &ActionEngine::m_overwritten>;

namespace {

std::vector<std::string> g_log;
std::vector<LogLevel>    g_levels;

void capture(LogLevel level, const char* message)
{
    g_log.emplace_back(message);
    g_levels.push_back(level);
}

SomeIpHeader header(uint16_t client)
{
    SomeIpHeader h{};
    h.serviceId = 0x1001U;
    h.methodId  = 0x002AU;
    h.clientId  = client;
    return h;
}

class ActionEngineTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        g_log.clear();
        g_levels.clear();
    }
};

constexpr EvalResult kCaller = violation(ViolationReason::kUnauthorisedCaller);

} // namespace

TEST_F(ActionEngineTest, ViolationIsRecordedAndWritten)
{
    ActionEngine actions(&capture, false);
    EXPECT_TRUE(actions.process(kCaller, header(0x0099U), ipv4(192U, 0U, 2U, 200U), 1234U));
    ASSERT_EQ(actions.recordCount(), 1U);
    const AlertRecord& r = actions.records()[0];
    EXPECT_EQ(r.firstMs, 1234U);
    EXPECT_EQ(r.lastMs, 1234U);
    EXPECT_EQ(r.count, 1U);
    EXPECT_EQ(r.sourceIpv4, 0xC00002C8U);
    EXPECT_EQ(r.clientId, 0x0099U);
    EXPECT_EQ(r.serviceId, 0x1001U);
    EXPECT_EQ(r.methodId, 0x002AU);
    EXPECT_EQ(r.violationCode, 1U);
    ASSERT_EQ(g_log.size(), 1U);
    EXPECT_EQ(g_log[0], "[IDPS] UNAUTHORISED_CALLER service=0x1001 method=0x002A client=0x0099 "
                        "source=192.0.2.200 count=1");
    EXPECT_EQ(g_levels[0], LogLevel::kError);
}

TEST_F(ActionEngineTest, AcceptedMessagesAreWrittenOnRequestOnly)
{
    ActionEngine quiet(&capture, false);
    EXPECT_FALSE(quiet.process(pass(), header(1U), 0U, 0U));
    EXPECT_TRUE(g_log.empty());
    ActionEngine verbose(&capture, true);
    EXPECT_FALSE(verbose.process(pass(), header(1U), 0U, 0U));
    ASSERT_EQ(g_log.size(), 1U);
    EXPECT_EQ(g_log[0], "[IDPS] PASS service=0x1001 method=0x002A client=0x0001 source=0.0.0.0 count=1");
    EXPECT_EQ(g_levels[0], LogLevel::kInfo);
    EXPECT_EQ(verbose.recordCount(), 0U);
}

TEST_F(ActionEngineTest, FloodOfOneKindIsOneRecordAndOneMessagePerSecond)
{
    ActionEngine actions(&capture, false);
    for (uint32_t i = 0U; i < 10000U; ++i)
    {
        EXPECT_TRUE(actions.process(kCaller, header(7U), 1U, i));
    }
    EXPECT_EQ(actions.recordCount(), 1U);
    EXPECT_EQ(actions.records()[0].count, 10000U);
    EXPECT_EQ(actions.records()[0].firstMs, 0U);
    EXPECT_EQ(actions.records()[0].lastMs, 9999U);
    EXPECT_EQ(g_log.size(), 1U);
    actions.tickSecond();
    ASSERT_EQ(g_log.size(), 2U);
    EXPECT_NE(g_log[1].find("count=10000"), std::string::npos);
    actions.tickSecond();
    EXPECT_EQ(g_log.size(), 2U);
}

TEST_F(ActionEngineTest, CountersStopAtTheirLargestValue)
{
    ActionEngine actions(nullptr, false);
    (void)actions.process(kCaller, header(7U), 1U, 0U);
    const_cast<AlertRecord&>(actions.records()[0]).count = UINT32_MAX - 1U;
    for (uint32_t i = 1U; i <= 3U; ++i)
    {
        (void)actions.process(kCaller, header(7U), 1U, i);
        EXPECT_EQ(actions.records()[0].count, UINT32_MAX);
        EXPECT_EQ(actions.records()[0].lastMs, i);
    }
    actions.*memberOf(Overwritten{}) = UINT32_MAX - 1U;
    for (uint16_t i = 0U; i < (kAlertLogCapacity + 3U); ++i)
    {
        (void)actions.process(kCaller, header(static_cast<uint16_t>(100U + i)), 1U, 0U);
    }
    EXPECT_EQ(actions.overwrittenRecords(), UINT32_MAX);
}

TEST_F(ActionEngineTest, EveryPartOfTheSignatureMakesARecord)
{
    ActionEngine actions(nullptr, true);
    SomeIpHeader h = header(1U);
    (void)actions.process(kCaller, h, 1U, 0U);
    (void)actions.process(violation(ViolationReason::kE2eViolation), h, 1U, 0U);
    (void)actions.process(kCaller, h, 2U, 0U);
    (void)actions.process(kCaller, header(2U), 1U, 0U);
    h.serviceId = 1U;
    (void)actions.process(kCaller, h, 1U, 0U);
    h.methodId = 1U;
    (void)actions.process(kCaller, h, 1U, 0U);
    EXPECT_EQ(actions.recordCount(), 6U);
    (void)actions.process(pass(), h, 1U, 0U);
    EXPECT_EQ(actions.recordCount(), 6U);
}

TEST_F(ActionEngineTest, OldestRecordMakesRoom)
{
    ActionEngine actions(&capture, false);
    for (uint16_t i = 0U; i < (kAlertLogCapacity + 3U); ++i)
    {
        (void)actions.process(kCaller, header(i), 0U, i);
    }
    EXPECT_EQ(actions.recordCount(), kAlertLogCapacity);
    EXPECT_EQ(actions.overwrittenRecords(), 3U);
    EXPECT_EQ(actions.records()[2].clientId, kAlertLogCapacity + 2U);
    EXPECT_EQ(actions.records()[3].clientId, 3U);
    EXPECT_EQ(g_log.size(), kMaxNewAlertMessagesPerSec); // Limit for changing signatures
    actions.tickSecond();
    (void)actions.process(kCaller, header(0xFFFFU), 0U, 0U);
    EXPECT_EQ(g_log.size(), kMaxNewAlertMessagesPerSec + 1U);
}

TEST_F(ActionEngineTest, EveryReasonHasAText)
{
    ActionEngine actions(&capture, false);
    for (uint8_t i = 1U; i <= kViolationReasonCount; ++i)
    {
        (void)actions.process(violation(static_cast<ViolationReason>(i)), header(1U), 0xFFFFFFFFU, 0U);
    }
    const char* const texts[] = {"UNAUTHORISED_CALLER", "RATE_EXCEEDED", "SD_FLOOD", "MALFORMED",
                                 "E2E", "NOT_INSPECTABLE", "UNKNOWN"};
    ASSERT_EQ(g_log.size(), 7U);
    for (std::size_t i = 0U; i < 7U; ++i)
    {
        EXPECT_EQ(g_log[i].find(std::string("[IDPS] ") + texts[i] + " service="), 0U) << g_log[i];
        EXPECT_NE(g_log[i].find("source=255.255.255.255"), std::string::npos);
        EXPECT_LT(g_log[i].size(), kLogMessageLen);
    }
}
