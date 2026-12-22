// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        IdpsAgent.hpp
 * @brief       The agent in its two modes. Monitoring: it receives copies of the frames of
 *              one interface and reports violations. In-line: it is the only connection
 *              between two interfaces, forwards accepted frames in both directions and does
 *              not forward the others.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, POSIX.1-2017
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_IDPS_AGENT_HPP
#define NORXS_IDPS_AGENT_HPP

#include "FrameInspector.hpp"
#include "FrameTransmitter.hpp"
#include "PacketCapture.hpp"

#include <array>
#include <atomic>
#include <cstdint>

namespace norxs {
namespace idps {

struct AgentConfig
{
    const char* ifname;     ///< Interface
    const char* peerIfname; ///< Second interface of the in-line mode, nullptr for monitoring
    bool        logPass;    ///< Write a message for every accepted SOME/IP message too
};

struct AgentStats
{
    InspectorStats inspector;
    uint64_t       forwarded;   ///< In-line mode: frames sent on the other interface
    uint64_t       sendErrors;  ///< In-line mode: accepted frames that could not be sent
    uint64_t       kernelDrops; ///< Frames lost before the inspection, the ring was full
};

class IdpsAgent
{
public:
    IdpsAgent(const AgentConfig& config, LogWriteFn logWrite) noexcept;

    /// Open the sockets. The process needs no privileges after this call.
    /// @return false with errno.
    bool open() noexcept;

    /// Process frames until stop() is called. Sleeps while there are none.
    /// @return false with errno if waiting for frames has failed.
    bool run() noexcept;

    /// May be called from a signal handler.
    void stop() noexcept { m_stop.store(true); }

    const AgentStats& stats() noexcept;

private:
    static constexpr std::size_t kMaxPorts = 2U;

    /// One interface with the transmitter of the opposite one.
    struct Port
    {
        PacketCapture    capture{};
        FrameTransmitter opposite{};
    };

    void processPort(Port& port, uint32_t nowMs) noexcept;
    void tick(uint32_t nowMs) noexcept;

    AgentConfig                 m_config;
    LogWriteFn                  m_logWrite;
    FrameInspector              m_inspector;
    std::array<Port, kMaxPorts> m_ports{};
    std::size_t                 m_portCount;
    AgentStats                  m_stats{};
    uint64_t                    m_reportedLoss{0U};
    uint32_t                    m_lastTickMs{0U};
    std::atomic<bool>           m_stop{false};

    IdpsAgent(const IdpsAgent&)            = delete;
    IdpsAgent& operator=(const IdpsAgent&) = delete;
};

} // namespace idps
} // namespace norxs

#endif // NORXS_IDPS_AGENT_HPP
