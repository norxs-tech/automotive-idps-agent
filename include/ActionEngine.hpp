// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        ActionEngine.hpp
 * @brief       Records violations and writes log messages. Violations with the same
 *              signature share one record with a counter, so that a flood of one kind
 *              neither fills the log nor displaces the other records.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, ISO/SAE 21434
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_ACTION_ENGINE_HPP
#define NORXS_ACTION_ENGINE_HPP

#include "RuleEngine.hpp"
#include "SomeIpDissector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace norxs {
namespace idps {

/// Length of a log message with its terminating zero.
static constexpr std::size_t kLogMessageLen = 128U;

static constexpr std::size_t kAlertLogCapacity = 32U;

/// Messages about new signatures per second. The records are complete in any case.
static constexpr uint32_t kMaxNewAlertMessagesPerSec = 32U;

struct AlertRecord
{
    uint32_t firstMs;         ///< Monotonic time of the first occurrence
    uint32_t lastMs;          ///< Monotonic time of the last occurrence
    uint32_t count;           ///< Number of occurrences, stops at its maximum
    uint32_t sourceIpv4;      ///< Host byte order, 0 if there is none
    uint16_t clientId;
    uint16_t serviceId;
    uint16_t methodId;
    uint8_t  violationCode;   ///< ViolationReason
    uint8_t  changed;         ///< 1 if count has changed since the last summary
};

static_assert(sizeof(AlertRecord) == 24U, "Layout for a transfer by shared memory");

enum class LogLevel : uint8_t
{
    kInfo  = 1U,
    kWarn  = 2U,
    kError = 3U
};

/// Receives the log messages, for example the DLT library of the platform.
using LogWriteFn = void (*)(LogLevel level, const char* message);

class ActionEngine
{
public:
    /**
     * @param logWrite  Receiver of the messages, nullptr for none.
     * @param logPass   Also write a message for every accepted SOME/IP message.
     */
    ActionEngine(LogWriteFn logWrite, bool logPass) noexcept;

    /**
     * @param hdr  Header of the message. All zero if the frame has none.
     * @return true if the frame has to be dropped.
     */
    bool process(const EvalResult& result, const SomeIpHeader& hdr, uint32_t sourceIpv4,
                 uint32_t nowMs) noexcept;

    /// Write one summary for every record whose count has changed. Call it once per second.
    void tickSecond() noexcept;

    const std::array<AlertRecord, kAlertLogCapacity>& records() const noexcept { return m_records; }
    std::size_t recordCount() const noexcept { return m_recordCount; }

    /// Records that had to make room for a new signature.
    uint32_t overwrittenRecords() const noexcept { return m_overwritten; }

private:
    void write(LogLevel level, ViolationReason reason, const AlertRecord& record) const noexcept;

    LogWriteFn m_logWrite;
    bool       m_logPass;
    uint32_t   m_newMessages{0U};

    std::array<AlertRecord, kAlertLogCapacity> m_records{};
    std::size_t m_recordCount{0U};
    std::size_t m_next{0U}; ///< Oldest record when the log is full
    uint32_t    m_overwritten{0U};

    ActionEngine(const ActionEngine&)            = delete;
    ActionEngine& operator=(const ActionEngine&) = delete;
};

} // namespace idps
} // namespace norxs

#endif // NORXS_ACTION_ENGINE_HPP
