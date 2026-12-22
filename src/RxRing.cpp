// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        RxRing.cpp
 * @brief       Walk through the blocks of a TPACKET_V3 ring.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, Linux packet(7), TPACKET_V3
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "RxRing.hpp"

#include <linux/if_packet.h>

namespace norxs {
namespace idps {

namespace {

constexpr uint16_t kTpidVlan = 0x8100U;

/// The kernel aligns the block and every frame header to TPACKET_ALIGNMENT, at least to
/// the alignment of these structures.
tpacket_block_desc* descriptor(uint8_t* block) noexcept
{
    return reinterpret_cast<tpacket_block_desc*>(block); // NOLINT: layout given by the kernel
}

const tpacket3_hdr* frameHeader(const uint8_t* p) noexcept
{
    return reinterpret_cast<const tpacket3_hdr*>(p); // NOLINT: layout given by the kernel
}

/// @return true if [offset, offset + len) is within a block.
bool within(uint32_t blockSize, uint32_t offset, uint32_t len) noexcept
{
    return (offset <= blockSize) && (len <= (blockSize - offset));
}

} // namespace

void RxRing::attach(uint8_t* base, uint32_t blockSize, uint32_t blockCount) noexcept
{
    m_base       = base;
    m_blockSize  = blockSize;
    m_blockCount = blockCount;
    m_current    = 0U;
    m_framesLeft = 0U;
    m_nextOffset = 0U;
    m_inBlock    = false;
}

uint8_t* RxRing::block() const noexcept
{
    return m_base + (static_cast<std::size_t>(m_current) * m_blockSize);
}

void RxRing::releaseBlock() noexcept
{
    // The kernel writes into the block as soon as it sees the new status.
    __atomic_store_n(&descriptor(block())->hdr.bh1.block_status,
                     static_cast<uint32_t>(TP_STATUS_KERNEL), __ATOMIC_RELEASE);
    m_current    = (m_current + 1U) % m_blockCount;
    m_framesLeft = 0U;
    m_inBlock    = false;
}

bool RxRing::next(CapturedFrame& frame) noexcept
{
    if (m_base == nullptr)
    {
        return false;
    }
    // Every turn takes a new block, so the loop ends after one round of the ring.
    for (uint32_t turn = 0U; turn <= m_blockCount; ++turn)
    {
        if (m_inBlock && (m_framesLeft == 0U))
        {
            releaseBlock();
        }
        uint8_t* const b = block();
        if (!m_inBlock)
        {
            const tpacket_hdr_v1& h = descriptor(b)->hdr.bh1;
            if ((__atomic_load_n(&h.block_status, __ATOMIC_ACQUIRE) & TP_STATUS_USER) == 0U)
            {
                return false;
            }
            m_inBlock    = true;
            m_framesLeft = h.num_pkts;
            m_nextOffset = h.offset_to_first_pkt;
            if (m_framesLeft == 0U)
            {
                continue;
            }
        }

        if (!within(m_blockSize, m_nextOffset, sizeof(tpacket3_hdr)))
        {
            ++m_damagedBlocks;
            m_framesLeft = 0U;
            continue;
        }
        const uint32_t      offset = m_nextOffset;
        const tpacket3_hdr* pkt    = frameHeader(b + offset);
        const uint32_t      room   = m_blockSize - offset;
        if ((!within(room, pkt->tp_mac, pkt->tp_snaplen)) || (pkt->tp_next_offset > room))
        {
            ++m_damagedBlocks;
            m_framesLeft = 0U;
            continue;
        }

        frame.data       = b + offset + pkt->tp_mac;
        frame.len        = pkt->tp_snaplen;
        frame.wireLen    = pkt->tp_len;
        frame.hasVlanTag = (pkt->tp_status & TP_STATUS_VLAN_VALID) != 0U;
        frame.vlanTpid   = ((pkt->tp_status & TP_STATUS_VLAN_TPID_VALID) != 0U) ? pkt->hv1.tp_vlan_tpid : kTpidVlan;
        frame.vlanTci    = static_cast<uint16_t>(pkt->hv1.tp_vlan_tci & 0xFFFFU);

        --m_framesLeft;
        m_nextOffset = offset + pkt->tp_next_offset;
        return true;
    }
    return false;
}

} // namespace idps
} // namespace norxs
