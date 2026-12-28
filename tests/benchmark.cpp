// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        benchmark.cpp
 * @brief       Time of FrameInspector::inspect() for typical frames. The clock itself takes
 *              some of the time; its share is measured and printed. The numbers belong to
 *              the machine on which the program runs.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, POSIX.1-2017
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "FrameInspector.hpp"
#include "test_frames.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <vector>

using namespace norxs::idps;

namespace {

constexpr std::size_t kSamples = 200000U;

uint64_t nowNs()
{
    timespec ts{};
    (void)::clock_gettime(CLOCK_MONOTONIC, &ts);
    return (static_cast<uint64_t>(ts.tv_sec) * 1000000000U) + static_cast<uint64_t>(ts.tv_nsec);
}

void print(const char* name, std::vector<uint64_t>& ns)
{
    std::sort(ns.begin(), ns.end());
    (void)std::printf("%-44s median %5llu ns   p99 %5llu ns   p99.99 %6llu ns\n", name,
                      static_cast<unsigned long long>(ns[ns.size() / 2U]),
                      static_cast<unsigned long long>(ns[(ns.size() * 99U) / 100U]),
                      static_cast<unsigned long long>(ns[(ns.size() * 9999U) / 10000U]));
}

template <typename MakeFrame>
void run(const char* name, bool expected, MakeFrame makeFrame)
{
    FrameInspector        inspector(nullptr, false);
    std::vector<uint64_t> ns(kSamples);
    for (std::size_t i = 0U; i < kSamples; ++i)
    {
        const test::Bytes f       = makeFrame(static_cast<uint16_t>(i));
        const uint64_t    start   = nowNs();
        const bool        verdict = inspector.inspect(f.data(), f.size(), f.size(), static_cast<uint32_t>(i));
        ns[i]                     = nowNs() - start;
        if (verdict != expected)
        {
            (void)std::printf("%s: unexpected verdict\n", name);
            return;
        }
        if ((i % 100U) == 0U)
        {
            inspector.tickSecond();
        }
    }
    print(name, ns);
}

test::Bytes frame(const test::Bytes& payload)
{
    test::Frame f;
    f.payload = payload;
    return f.bytes();
}

} // namespace

int main()
{
    std::vector<uint64_t> clock(kSamples);
    for (uint64_t& ns : clock)
    {
        const uint64_t start = nowNs();
        ns                   = nowNs() - start;
    }
    print("clock only", clock);

    run("accepted: torque request with E2E check", true,
        [](uint16_t i) { return frame(test::torqueRequest(i)); });
    run("accepted: message without a rule", true, [](uint16_t) { return frame(test::Message{}.bytes()); });
    run("accepted: datagram on another port", true, [](uint16_t) {
        test::Frame f;
        f.destPort = 13400U;
        f.payload.assign(1400U, 0U);
        return f.bytes();
    });
    run("violation: wrong client ID", false, [](uint16_t) {
        test::Message m = test::chargeCurrent();
        m.client        = 0x0099U;
        return frame(m.bytes());
    });
    run("violation: 32 different signatures", false, [](uint16_t i) {
        test::Message m = test::chargeCurrent();
        m.client        = static_cast<uint16_t>(0x100U + (i % 32U));
        return frame(m.bytes());
    });
    return 0;
}
