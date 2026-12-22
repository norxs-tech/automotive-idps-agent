// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        fuzz_inspector.cpp
 * @brief       libFuzzer target for the whole path from the frame to the verdict. The first
 *              byte of the input selects how the rest is used: as a frame, as an IP packet, or
 *              as the payload of a UDP datagram on a SOME/IP port, so that the fuzzer reaches
 *              the inner checks quickly.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "FrameInspector.hpp"
#include "test_frames.hpp"

#include <cstdlib>

using namespace norxs::idps;

namespace {

void require(bool condition)
{
    if (!condition)
    {
        std::abort();
    }
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, std::size_t size)
{
    static FrameInspector inspector(nullptr, false);
    static uint32_t       now = 0U;
    if ((size == 0U) || (size > 1500U))
    {
        return 0;
    }
    const test::Bytes rest(data + 1, data + size);
    test::Bytes       frame;
    switch (data[0] % 3U)
    {
        case 0U: frame = rest; break;
        case 1U:
            frame = test::Frame::macs();
            test::append(frame, {0x08U, 0x00U});
            test::append(frame, rest);
            break;
        default:
        {
            test::Frame f;
            f.payload = rest;
            frame     = f.bytes();
            break;
        }
    }

    const Datagram d = EthernetDecoder::decode(frame.data(), frame.size());
    if (d.kind == PacketKind::kUdp)
    {
        require((d.payload >= frame.data()) && ((d.payload + d.payloadLen) <= (frame.data() + frame.size())));
    }
    const uint64_t violations = inspector.stats().violations;
    const bool     accepted   = inspector.inspect(frame.data(), frame.size(), frame.size(), now);
    require(inspector.stats().violations == (accepted ? violations : (violations + 1U)));

    ++now;
    if ((now % 1000U) == 0U)
    {
        inspector.tickSecond();
    }
    return 0;
}
