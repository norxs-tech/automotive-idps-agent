// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        rx_ring_test.cpp
 * @brief       Tests of the receive ring with blocks in the layout of the kernel.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, Linux packet(7), TPACKET_V3
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "RxRing.hpp"

#include <array>
#include <cstring>
#include <gtest/gtest.h>
#include <linux/if_packet.h>
#include <vector>

using namespace norxs::idps;

namespace {

constexpr uint32_t kBlock  = 4096U;
constexpr uint32_t kBlocks = 3U;

class RxRingTest : public ::testing::Test
{
protected:
    void SetUp() override
    {
        for (uint32_t i = 0U; i < kBlocks; ++i)
        {
            desc(i)->version = TPACKET_V3; // As the kernel does
        }
        m_ring.attach(m_memory.data(), kBlock, kBlocks);
    }

    tpacket_block_desc* desc(uint32_t block)
    {
        return reinterpret_cast<tpacket_block_desc*>(m_memory.data() + (block * kBlock));
    }

    tpacket3_hdr* packet(uint32_t block, uint32_t offset)
    {
        return reinterpret_cast<tpacket3_hdr*>(m_memory.data() + (block * kBlock) + offset);
    }

    /// Fill a block with frames of the given first bytes and hand it over.
    void fill(uint32_t block, const std::vector<uint8_t>& marks)
    {
        uint32_t offset = 48U;
        desc(block)->hdr.bh1.offset_to_first_pkt = offset;
        desc(block)->hdr.bh1.num_pkts            = static_cast<uint32_t>(marks.size());
        for (std::size_t i = 0U; i < marks.size(); ++i)
        {
            tpacket3_hdr* p = packet(block, offset);
            *p              = tpacket3_hdr{};
            p->tp_mac       = 82U;
            p->tp_snaplen   = 60U;
            p->tp_len       = 60U;
            p->tp_next_offset = ((i + 1U) < marks.size()) ? 160U : 0U;
            m_memory[(block * kBlock) + offset + 82U] = marks[i];
            offset += 160U;
        }
        desc(block)->hdr.bh1.block_status = TP_STATUS_USER;
    }

    std::vector<uint8_t> readAll()
    {
        std::vector<uint8_t> marks;
        CapturedFrame        f{};
        while (m_ring.next(f))
        {
            EXPECT_EQ(f.len, 60U);
            marks.push_back(f.data[0]);
        }
        return marks;
    }

    alignas(16) std::array<uint8_t, kBlock * kBlocks> m_memory{};
    RxRing m_ring{};
};

} // namespace

TEST_F(RxRingTest, EmptyRingHasNoFrame)
{
    CapturedFrame f{};
    EXPECT_FALSE(m_ring.next(f));
    RxRing detached;
    EXPECT_FALSE(detached.next(f));
}

TEST_F(RxRingTest, EveryFrameOfABlockIsRead)
{
    fill(0U, {1U, 2U, 3U});
    fill(1U, {4U});
    EXPECT_EQ(readAll(), (std::vector<uint8_t>{1U, 2U, 3U, 4U}));
    EXPECT_EQ(desc(0U)->hdr.bh1.block_status, static_cast<uint32_t>(TP_STATUS_KERNEL));
    EXPECT_EQ(desc(1U)->hdr.bh1.block_status, static_cast<uint32_t>(TP_STATUS_KERNEL));
}

TEST_F(RxRingTest, BlockIsKeptUntilItsLastFrameIsDone)
{
    fill(0U, {1U, 2U});
    CapturedFrame f{};
    ASSERT_TRUE(m_ring.next(f));
    ASSERT_TRUE(m_ring.next(f));
    EXPECT_EQ(desc(0U)->hdr.bh1.block_status, static_cast<uint32_t>(TP_STATUS_USER));
    EXPECT_FALSE(m_ring.next(f));
    EXPECT_EQ(desc(0U)->hdr.bh1.block_status, static_cast<uint32_t>(TP_STATUS_KERNEL));
}

TEST_F(RxRingTest, RingGoesRound)
{
    for (uint8_t i = 0U; i < 10U; ++i)
    {
        fill(i % kBlocks, {i});
        EXPECT_EQ(readAll(), (std::vector<uint8_t>{i}));
    }
    fill(1U, {21U});
    fill(2U, {22U});
    fill(0U, {23U});
    EXPECT_EQ(readAll(), (std::vector<uint8_t>{21U, 22U, 23U}));
}

TEST_F(RxRingTest, EmptyBlocksAreSkipped)
{
    fill(0U, {});
    fill(1U, {5U});
    EXPECT_EQ(readAll(), (std::vector<uint8_t>{5U}));
}

TEST_F(RxRingTest, VlanTagAndLengthOnTheWire)
{
    fill(0U, {1U, 2U, 3U});
    tpacket3_hdr* p   = packet(0U, 48U);
    p->tp_len         = 1500U;
    p->tp_status      = TP_STATUS_VLAN_VALID | TP_STATUS_VLAN_TPID_VALID;
    p->hv1.tp_vlan_tci  = 0x6064U;
    p->hv1.tp_vlan_tpid = 0x88A8U;
    packet(0U, 208U)->tp_status      = TP_STATUS_VLAN_VALID;
    packet(0U, 208U)->hv1.tp_vlan_tci = 0x0001U;

    CapturedFrame f{};
    ASSERT_TRUE(m_ring.next(f));
    EXPECT_EQ(f.wireLen, 1500U);
    EXPECT_TRUE(f.hasVlanTag);
    EXPECT_EQ(f.vlanTpid, 0x88A8U);
    EXPECT_EQ(f.vlanTci, 0x6064U);
    ASSERT_TRUE(m_ring.next(f));
    EXPECT_TRUE(f.hasVlanTag);
    EXPECT_EQ(f.vlanTpid, 0x8100U);
    EXPECT_EQ(f.vlanTci, 1U);
    ASSERT_TRUE(m_ring.next(f));
    EXPECT_FALSE(f.hasVlanTag);
}

TEST_F(RxRingTest, OffsetsOutsideTheBlockAreNotFollowed)
{
    const auto damaged = [this]() {
        const uint32_t before = m_ring.damagedBlocks();
        CapturedFrame  f{};
        while (m_ring.next(f))
        {
            EXPECT_LE(f.data + f.len, m_memory.data() + m_memory.size());
        }
        return m_ring.damagedBlocks() - before;
    };
    fill(0U, {1U});
    desc(0U)->hdr.bh1.offset_to_first_pkt = kBlock - 8U;
    EXPECT_EQ(damaged(), 1U);
    // Behind the end of the block, where the next block begins
    fill(1U, {1U});
    desc(1U)->hdr.bh1.offset_to_first_pkt = kBlock + 48U;
    EXPECT_EQ(damaged(), 1U);
    fill(2U, {1U});
    packet(2U, 48U)->tp_mac     = kBlock;
    packet(2U, 48U)->tp_snaplen = 0U;
    EXPECT_EQ(damaged(), 1U);
    fill(0U, {});
    EXPECT_EQ(damaged(), 0U);
    fill(1U, {1U});
    packet(1U, 48U)->tp_snaplen = kBlock;
    EXPECT_EQ(damaged(), 1U);
    fill(2U, {1U, 2U});
    packet(2U, 48U)->tp_next_offset = 0xFFFFFFF0U;
    EXPECT_EQ(damaged(), 1U);
    fill(0U, {7U});
    EXPECT_EQ(readAll(), (std::vector<uint8_t>{7U}));
}
