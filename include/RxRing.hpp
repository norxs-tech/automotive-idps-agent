// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        RxRing.hpp
 * @brief       Reads the frames of a TPACKET_V3 receive ring one by one and returns a block
 *              to the kernel after its last frame. Works on memory only and is tested with
 *              blocks that the tests write themselves.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, Linux packet(7), TPACKET_V3
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_RX_RING_HPP
#define NORXS_RX_RING_HPP

#include <cstddef>
#include <cstdint>

namespace norxs {
namespace idps {

/// Frame in the ring. Valid until the next call of RxRing::next().
struct CapturedFrame
{
    const uint8_t* data;       ///< From the destination MAC address on
    std::size_t    len;        ///< Captured bytes
    std::size_t    wireLen;    ///< Length on the network
    bool           hasVlanTag; ///< The kernel has taken a VLAN tag out of the frame
    uint16_t       vlanTpid;   ///< EtherType of the tag, 0x8100 or 0x88A8
    uint16_t       vlanTci;    ///< Priority and VLAN ID
};

class RxRing
{
public:
    RxRing() noexcept = default;

    /// @param base  Memory of blockCount blocks, nullptr to detach.
    void attach(uint8_t* base, uint32_t blockSize, uint32_t blockCount) noexcept;

    /// @return false if there is no frame: the next block belongs to the kernel.
    bool next(CapturedFrame& frame) noexcept;

    /// Blocks whose offsets did not fit into the block. Their other frames are lost.
    uint32_t damagedBlocks() const noexcept { return m_damagedBlocks; }

private:
    uint8_t* block() const noexcept;
    void     releaseBlock() noexcept;

    uint8_t* m_base{nullptr};
    uint32_t m_blockSize{0U};
    uint32_t m_blockCount{0U};
    uint32_t m_current{0U};
    uint32_t m_framesLeft{0U};
    uint32_t m_nextOffset{0U}; ///< Next frame in the current block
    bool     m_inBlock{false};
    uint32_t m_damagedBlocks{0U};

    RxRing(const RxRing&)            = delete;
    RxRing& operator=(const RxRing&) = delete;
};

} // namespace idps
} // namespace norxs

#endif // NORXS_RX_RING_HPP
