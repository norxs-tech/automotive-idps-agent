// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        IdpsAgent.cpp
 * @brief       Loop of the agent: wait for frames, inspect them, forward the accepted ones in
 *              the in-line mode, and start a new window of the rules every second.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, POSIX.1-2017
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "IdpsAgent.hpp"

#include <cerrno>
#include <ctime>
#include <poll.h>

namespace norxs {
namespace idps {

namespace {

constexpr uint32_t kTickMs         = 1000U;
constexpr int      kPollMs         = 100;  ///< Longest delay of a stop or a tick without frames
constexpr uint32_t kFramesPerRound = 256U; ///< Then it is the turn of the other interface

uint32_t monotonicMs() noexcept
{
    timespec now{};
    (void)::clock_gettime(CLOCK_MONOTONIC, &now);
    const uint64_t ms = (static_cast<uint64_t>(now.tv_sec) * 1000U) +
                        (static_cast<uint64_t>(now.tv_nsec) / 1000000U);
    return static_cast<uint32_t>(ms & 0xFFFFFFFFU);
}

} // namespace

IdpsAgent::IdpsAgent(const AgentConfig& config, LogWriteFn logWrite) noexcept
    : m_config(config),
      m_logWrite(logWrite),
      m_inspector(logWrite, config.logPass),
      m_portCount((config.peerIfname == nullptr) ? 1U : 2U)
{
}

bool IdpsAgent::open() noexcept
{
    if (m_portCount == 1U)
    {
        return m_ports[0].capture.open(m_config.ifname, false);
    }
    return m_ports[0].capture.open(m_config.ifname, true) &&
           m_ports[1].capture.open(m_config.peerIfname, true) &&
           m_ports[0].opposite.open(m_config.peerIfname) && m_ports[1].opposite.open(m_config.ifname);
}

void IdpsAgent::processPort(Port& port, uint32_t nowMs) noexcept
{
    CapturedFrame frame{};
    for (uint32_t i = 0U; (i < kFramesPerRound) && port.capture.next(frame); ++i)
    {
        const bool accepted = m_inspector.inspect(frame.data, frame.len, frame.wireLen, nowMs);
        if (accepted && (m_portCount == 2U))
        {
            if (port.opposite.send(frame))
            {
                ++m_stats.forwarded;
            }
            else
            {
                ++m_stats.sendErrors;
            }
        }
    }
}

void IdpsAgent::tick(uint32_t nowMs) noexcept
{
    m_lastTickMs = nowMs;
    m_inspector.tickSecond();

    const uint64_t loss = stats().kernelDrops + m_stats.sendErrors;
    if ((loss != m_reportedLoss) && (m_logWrite != nullptr))
    {
        m_logWrite(LogLevel::kWarn, "[IDPS] LOSS frames were lost: ring full or transmission failed");
    }
    m_reportedLoss = loss;
}

bool IdpsAgent::run() noexcept
{
    m_lastTickMs = monotonicMs();
    std::array<pollfd, kMaxPorts> fds{};
    for (std::size_t i = 0U; i < m_portCount; ++i)
    {
        fds[i].fd     = m_ports[i].capture.fd();
        fds[i].events = POLLIN;
    }

    while (!m_stop.load())
    {
        if ((::poll(fds.data(), m_portCount, kPollMs) < 0) && (errno != EINTR))
        {
            return false;
        }
        const uint32_t nowMs = monotonicMs();
        for (std::size_t i = 0U; i < m_portCount; ++i)
        {
            // An interface that goes down leaves an error on the socket, which would make
            // poll() return at once until it is read. Reception goes on when it is up again.
            if (((static_cast<uint32_t>(fds[i].revents) & static_cast<uint32_t>(POLLERR)) != 0U) &&
                (m_ports[i].capture.takeError() != 0) && (m_logWrite != nullptr))
            {
                m_logWrite(LogLevel::kWarn, "[IDPS] INTERFACE down or in error");
            }
            processPort(m_ports[i], nowMs);
        }
        if ((nowMs - m_lastTickMs) >= kTickMs)
        {
            tick(nowMs);
        }
    }
    return true;
}

const AgentStats& IdpsAgent::stats() noexcept
{
    m_stats.inspector   = m_inspector.stats();
    m_stats.kernelDrops = 0U;
    for (std::size_t i = 0U; i < m_portCount; ++i)
    {
        m_stats.kernelDrops += m_ports[i].capture.kernelDrops();
    }
    return m_stats;
}

} // namespace idps
} // namespace norxs
