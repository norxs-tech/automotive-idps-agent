// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        frame_inspector_test.cpp
 * @brief       Tests of the whole path from an Ethernet frame to the verdict.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "FrameInspector.hpp"
#include "test_frames.hpp"

#include <gtest/gtest.h>

using namespace norxs::idps;

namespace {

class Inspector : public ::testing::Test
{
protected:
    bool accepted(const test::Bytes& f)
    {
        const test::Exact frame(f);
        return m_inspector.inspect(frame.data(), frame.size(), frame.size(), 0U);
    }

    void expectViolation(const test::Bytes& f, ViolationReason reason)
    {
        const uint64_t before = count(reason);
        const uint64_t violations = m_inspector.stats().violations;
        EXPECT_FALSE(accepted(f));
        EXPECT_EQ(count(reason), before + 1U);
        EXPECT_EQ(m_inspector.stats().violations, violations + 1U);
    }

    uint64_t count(ViolationReason reason) const
    {
        return m_inspector.stats().byReason[static_cast<std::size_t>(reason)];
    }

    FrameInspector m_inspector{nullptr, false};
};

test::Frame withMessages(const test::Bytes& messages)
{
    test::Frame f;
    f.payload = messages;
    return f;
}

} // namespace

TEST_F(Inspector, AcceptsTheTrafficOfThePolicy)
{
    EXPECT_TRUE(accepted(withMessages(test::torqueRequest(1U)).bytes()));
    EXPECT_TRUE(accepted(withMessages(test::chargeCurrent().bytes()).bytes()));
    test::Frame tagged = withMessages(test::torqueRequest(2U));
    tagged.vlan        = {0x81U, 0x00U, 0xC0U, 0x64U};
    EXPECT_TRUE(accepted(tagged.bytes()));
    EXPECT_EQ(m_inspector.stats().frames, 3U);
    EXPECT_EQ(m_inspector.stats().someIpFrames, 3U);
    EXPECT_EQ(m_inspector.stats().someIpMessages, 3U);
    EXPECT_EQ(m_inspector.stats().violations, 0U);
    EXPECT_EQ(count(ViolationReason::kNone), 3U);
}

TEST_F(Inspector, ForgedClientIdFromAnotherAddress)
{
    test::Frame f = withMessages(test::chargeCurrent().bytes());
    f.source      = ipv4(192U, 0U, 2U, 99U);
    expectViolation(f.bytes(), ViolationReason::kUnauthorisedCaller);
    ASSERT_EQ(m_inspector.actions().recordCount(), 1U);
    EXPECT_EQ(m_inspector.actions().records()[0].sourceIpv4, f.source);
    EXPECT_EQ(m_inspector.actions().records()[0].serviceId, kServiceIdBms);
}

TEST_F(Inspector, ViolationBehindAnAcceptedMessageIsFound)
{
    test::Bytes messages = test::Message{}.bytes();
    test::Message bad    = test::chargeCurrent();
    bad.client           = 1U;
    test::append(messages, bad.bytes());
    expectViolation(withMessages(messages).bytes(), ViolationReason::kUnauthorisedCaller);
    EXPECT_EQ(m_inspector.stats().someIpMessages, 2U);
}

TEST_F(Inspector, BytesBehindTheLastMessageAreAViolation)
{
    test::Bytes messages = test::Message{}.bytes();
    messages.push_back(0U);
    expectViolation(withMessages(messages).bytes(), ViolationReason::kMalformedFrame);
    expectViolation(withMessages({}).bytes(), ViolationReason::kMalformedFrame);
}

TEST_F(Inspector, SourcePortCountsToo)
{
    test::Frame f = withMessages({1U, 2U, 3U});
    f.sourcePort  = 30490U;
    f.destPort    = 50000U;
    expectViolation(f.bytes(), ViolationReason::kMalformedFrame);
}

TEST_F(Inspector, OtherTrafficPasses)
{
    test::Frame f = withMessages({1U, 2U, 3U});
    f.destPort    = 13400U;
    EXPECT_TRUE(accepted(f.bytes()));
    f.protocol = 6U;
    EXPECT_TRUE(accepted(f.bytes()));
    f.protocol = 1U;
    EXPECT_TRUE(accepted(f.bytes()));
    test::Bytes arp = test::Frame::macs();
    test::append(arp, {0x08U, 0x06U, 0U, 1U});
    EXPECT_TRUE(accepted(arp));
    test::Bytes udp(8U, 0U);
    udp[5] = 8U;
    EXPECT_TRUE(accepted(test::ipv6Frame(17U, udp)));
    EXPECT_EQ(m_inspector.stats().someIpFrames, 0U);
}

TEST_F(Inspector, WhatCannotBeInspectedIsAViolation)
{
    test::Frame f = withMessages(test::Message{}.bytes());
    f.protocol    = 6U;
    expectViolation(f.bytes(), ViolationReason::kNotInspectable); // TCP on a SOME/IP port
    f.protocol = 17U;
    f.fragment = 0x2000U;
    expectViolation(f.bytes(), ViolationReason::kNotInspectable);
    test::Bytes udp(8U, 0U);
    writeU16Be(&udp[2], 30501U);
    udp[5] = 8U;
    expectViolation(test::ipv6Frame(17U, udp), ViolationReason::kNotInspectable);

    const test::Bytes good = withMessages(test::Message{}.bytes()).bytes();
    EXPECT_FALSE(m_inspector.inspect(good.data(), good.size(), good.size() + 1U, 0U)); // Truncated
    EXPECT_EQ(count(ViolationReason::kNotInspectable), 4U);
}

TEST_F(Inspector, MalformedHeadersAreAViolation)
{
    test::Bytes b = withMessages(test::Message{}.bytes()).bytes();
    b[14]         = 0x41U;
    expectViolation(b, ViolationReason::kMalformedFrame);
}

TEST_F(Inspector, TickStartsANewWindow)
{
    test::Message sd;
    sd.service          = kSomeIpSdServiceId;
    sd.method           = 0x8100U;
    sd.type             = 0x02U;
    const test::Bytes f = withMessages(sd.bytes()).bytes();
    for (uint32_t i = 0U; i < kSdMessagesPerSec; ++i)
    {
        ASSERT_TRUE(accepted(f));
    }
    expectViolation(f, ViolationReason::kSomeIpSdFlood);
    m_inspector.tickSecond();
    EXPECT_TRUE(accepted(f));
}

TEST(FrameInspector, TickReportsRepeatedViolations)
{
    static uint32_t messages = 0U;
    FrameInspector  inspector([](LogLevel, const char*) { ++messages; }, false);
    test::Message   bad = test::chargeCurrent();
    bad.client          = 1U;
    const test::Exact frame(withMessages(bad.bytes()).bytes());
    EXPECT_FALSE(inspector.inspect(frame.data(), frame.size(), frame.size(), 0U));
    EXPECT_FALSE(inspector.inspect(frame.data(), frame.size(), frame.size(), 1U));
    EXPECT_EQ(messages, 1U);
    inspector.tickSecond();
    EXPECT_EQ(messages, 2U);
}
