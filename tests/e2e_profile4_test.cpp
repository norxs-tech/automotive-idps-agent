// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        e2e_profile4_test.cpp
 * @brief       Tests of AUTOSAR E2E Profile 4 with the examples of the specification.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, AUTOSAR PRS E2E Protocol (R22-11), Profile 4
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "E2eProfile4.hpp"
#include "test_frames.hpp"

#include <array>
#include <gtest/gtest.h>

using namespace norxs::idps;

namespace {

constexpr uint32_t kDataId = 0x0A0B0C0DU; // Example configuration, table 6.40

test::Bytes protectedData(uint16_t counter, std::size_t len = 24U, std::size_t offset = 8U)
{
    test::Bytes d(len, 0U);
    EXPECT_TRUE(e2eP4Protect(d.data(), d.size(), offset, kDataId, counter));
    return d;
}

E2eP4Status check(const test::Bytes& d, E2eP4State& state, uint16_t maxDelta = 1U)
{
    return e2eP4Check(d.data(), d.size(), 8U, kDataId, maxDelta, state);
}

} // namespace

TEST(E2eProfile4, CrcHasTheCheckValueOfThePolynomial)
{
    const char* const text = "123456789";
    test::Bytes       d(text, text + 9);
    EXPECT_EQ(crc32P4(d.data(), d.size(), 0U), 0x1697D06AU);
    EXPECT_EQ(crc32P4(&d[4], 5U, crc32P4(d.data(), 4U, 0U)), 0x1697D06AU);
}

TEST(E2eProfile4, ProtectMatchesTheExamplesOfTheSpecification)
{
    // Tables 6.42 and 6.43
    EXPECT_EQ(protectedData(0U, 16U, 0U),
              (test::Bytes{0x00, 0x10, 0x00, 0x00, 0x0a, 0x0b, 0x0c, 0x0d, 0x86, 0x2b, 0x05, 0x56, 0, 0, 0, 0}));
    EXPECT_EQ(protectedData(0U),
              (test::Bytes{0, 0, 0, 0, 0, 0, 0, 0, 0x00, 0x18, 0x00, 0x00, 0x0a, 0x0b, 0x0c, 0x0d,
                           0x69, 0xd7, 0x50, 0x2e, 0, 0, 0, 0}));
}

TEST(E2eProfile4, EveryChangedBitIsFound)
{
    const test::Bytes good = protectedData(1U);
    for (std::size_t bit = 0U; bit < (good.size() * 8U); ++bit)
    {
        test::Bytes d = good;
        d[bit / 8U] = static_cast<uint8_t>(d[bit / 8U] ^ (1U << (bit % 8U)));
        E2eP4State state{};
        EXPECT_EQ(check(d, state), E2eP4Status::kError) << bit;
        EXPECT_FALSE(state.valid);
    }
}

TEST(E2eProfile4, LengthAndDataIdBelongToTheCheck)
{
    E2eP4State  state{};
    test::Bytes d = protectedData(1U);
    d.push_back(0U);
    EXPECT_EQ(check(d, state), E2eP4Status::kError);
    d.resize(24U);
    EXPECT_EQ(e2eP4Check(d.data(), d.size(), 8U, kDataId + 1U, 1U, state), E2eP4Status::kError);
    EXPECT_EQ(check(d, state), E2eP4Status::kOk);
}

TEST(E2eProfile4, LengthFieldIsComparedWithTheData)
{
    // Wrong length, right CRC: the sender protected other data than it sent.
    test::Bytes d = protectedData(1U);
    writeU16Be(&d[8], static_cast<uint16_t>(d.size() + 4U));
    const uint32_t front = crc32P4(d.data(), 16U, 0U);
    writeU32Be(&d[16], crc32P4(&d[20], d.size() - 20U, front));
    E2eP4State state{};
    EXPECT_EQ(check(d, state), E2eP4Status::kError);
}

TEST(E2eProfile4, CounterMayWrapAndLoseMessages)
{
    E2eP4State state{};
    EXPECT_EQ(check(protectedData(0xFFFDU), state, 3U), E2eP4Status::kOk); // First message
    EXPECT_EQ(check(protectedData(0xFFFEU), state, 3U), E2eP4Status::kOk);
    EXPECT_EQ(check(protectedData(0xFFFFU), state, 3U), E2eP4Status::kOk);
    EXPECT_EQ(check(protectedData(0x0000U), state, 3U), E2eP4Status::kOk);
    EXPECT_EQ(check(protectedData(0x0003U), state, 3U), E2eP4Status::kOkSomeLost);
    EXPECT_EQ(check(protectedData(0x0007U), state, 3U), E2eP4Status::kWrongSequence);
}

TEST(E2eProfile4, RefusedMessagesDoNotMoveTheCounter)
{
    E2eP4State state{};
    EXPECT_EQ(check(protectedData(100U), state), E2eP4Status::kOk);
    EXPECT_EQ(check(protectedData(100U), state), E2eP4Status::kRepeated);
    EXPECT_EQ(check(protectedData(50U), state), E2eP4Status::kWrongSequence);
    EXPECT_EQ(check(protectedData(5000U), state), E2eP4Status::kWrongSequence);
    EXPECT_EQ(check(protectedData(101U), state), E2eP4Status::kOk);
}

TEST(E2eProfile4, LimitsOfTheLength)
{
    std::array<uint8_t, kE2eP4MaxDataLen + 1U> d{};
    E2eP4State                                 state{};
    EXPECT_TRUE(e2eP4Protect(d.data(), kE2eP4HeaderLen, 0U, kDataId, 0U));
    EXPECT_FALSE(e2eP4Protect(d.data(), kE2eP4HeaderLen - 1U, 0U, kDataId, 0U));
    EXPECT_TRUE(e2eP4Protect(d.data(), kE2eP4MaxDataLen, 8U, kDataId, 0U));
    EXPECT_EQ(e2eP4Check(d.data(), kE2eP4MaxDataLen, 8U, kDataId, 1U, state), E2eP4Status::kOk);
    EXPECT_FALSE(e2eP4Protect(d.data(), d.size(), 8U, kDataId, 0U));
    EXPECT_FALSE(e2eP4Protect(d.data(), 8U, 9U, kDataId, 0U)); // Offset behind the end
    EXPECT_FALSE(e2eP4Protect(nullptr, 24U, 8U, kDataId, 0U));
    EXPECT_EQ(e2eP4Check(nullptr, 24U, 8U, kDataId, 1U, state), E2eP4Status::kError);
    EXPECT_EQ(e2eP4Check(d.data(), 19U, 8U, kDataId, 1U, state), E2eP4Status::kError);
}
