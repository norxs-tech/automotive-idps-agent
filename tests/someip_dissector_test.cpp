// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        someip_dissector_test.cpp
 * @brief       Tests of the SOME/IP header check.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "SomeIpDissector.hpp"
#include "test_frames.hpp"

#include <algorithm>
#include <gtest/gtest.h>

using namespace norxs::idps;

TEST(SomeIpDissector, DecodesEveryField)
{
    test::Message m;
    m.service = 0x1234U;
    m.method  = 0x5678U;
    m.client  = 0x9ABCU;
    m.payload = {1U, 2U, 3U};
    test::Bytes b = m.bytes();
    b[10] = 0xDEU;
    b[11] = 0xF0U;
    b[13] = 7U;
    b[15] = 9U;

    const ParseResult r = SomeIpDissector::parse(b.data(), b.size());
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(r.header.serviceId, 0x1234U);
    EXPECT_EQ(r.header.methodId, 0x5678U);
    EXPECT_EQ(r.header.length, 11U);
    EXPECT_EQ(r.header.clientId, 0x9ABCU);
    EXPECT_EQ(r.header.sessionId, 0xDEF0U);
    EXPECT_EQ(r.header.protoVersion, 1U);
    EXPECT_EQ(r.header.ifaceVersion, 7U);
    EXPECT_EQ(r.header.msgType, SomeIpMsgType::kRequest);
    EXPECT_EQ(r.header.returnCode, 9U);
    EXPECT_EQ(r.header.protectedPtr, b.data() + 8);
    EXPECT_EQ(r.header.payloadPtr, b.data() + 16);
    EXPECT_EQ(r.header.payloadLen, 3U);
    EXPECT_EQ(r.messageLen, 19U);
}

TEST(SomeIpDissector, RefusesMissingAndShortInput)
{
    const test::Bytes b = test::Message{}.bytes();
    EXPECT_FALSE(SomeIpDissector::parse(nullptr, 16U).ok);
    const ParseResult r = SomeIpDissector::parse(b.data(), 15U);
    EXPECT_FALSE(r.ok);
    EXPECT_EQ(r.header.serviceId, 0U);
    EXPECT_TRUE(SomeIpDissector::parse(b.data(), 16U).ok);
}

TEST(SomeIpDissector, LengthHasToFitIntoTheBuffer)
{
    test::Bytes b = test::Message{}.bytes();
    const uint32_t refused[] = {0U, 7U, 9U, 0xFFFFFFF8U, 0xFFFFFFFFU};
    for (const uint32_t length : refused)
    {
        writeU32Be(&b[4], length);
        const ParseResult r = SomeIpDissector::parse(b.data(), b.size());
        EXPECT_FALSE(r.ok) << length;
        EXPECT_EQ(r.header.serviceId, 0x2000U) << "identifiers are kept for the report";
        EXPECT_EQ(r.header.payloadPtr, nullptr);
    }
}

TEST(SomeIpDissector, MessageMayBeFollowedByOthers)
{
    test::Bytes b = test::Message{}.bytes();
    test::append(b, test::Message{}.bytes());
    const ParseResult r = SomeIpDissector::parse(b.data(), b.size());
    ASSERT_TRUE(r.ok);
    EXPECT_EQ(r.messageLen, 16U);
}

TEST(SomeIpDissector, OnlyVersionOneIsAccepted)
{
    test::Bytes b = test::Message{}.bytes();
    b[12] = 0U;
    EXPECT_FALSE(SomeIpDissector::parse(b.data(), b.size()).ok);
    b[12] = 2U;
    EXPECT_FALSE(SomeIpDissector::parse(b.data(), b.size()).ok);
}

TEST(SomeIpDissector, OnlyTypesOfTheSpecificationAreAccepted)
{
    const test::Bytes known = {0x00U, 0x01U, 0x02U, 0x20U, 0x21U, 0x22U, 0x80U, 0x81U, 0xA0U, 0xA1U};
    for (uint32_t type = 0U; type <= 0xFFU; ++type)
    {
        test::Message m;
        m.type = static_cast<uint8_t>(type);
        const test::Bytes b        = m.bytes();
        const bool        expected = std::find(known.begin(), known.end(), m.type) != known.end();
        const ParseResult r        = SomeIpDissector::parse(b.data(), b.size());
        EXPECT_EQ(r.ok, expected) << type;
        if (expected)
        {
            EXPECT_EQ(static_cast<uint32_t>(r.header.msgType), type);
        }
    }
}
