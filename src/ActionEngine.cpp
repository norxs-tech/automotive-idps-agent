// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        ActionEngine.cpp
 * @brief       Alert records and text of the log messages. The text is assembled in a buffer
 *              on the stack that no append can leave.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, ISO/SAE 21434
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "ActionEngine.hpp"

namespace norxs {
namespace idps {

namespace {

constexpr char kHexDigits[] = "0123456789ABCDEF";

const char* reasonText(ViolationReason reason) noexcept
{
    switch (reason)
    {
        case ViolationReason::kNone:               return "PASS";
        case ViolationReason::kUnauthorisedCaller: return "UNAUTHORISED_CALLER";
        case ViolationReason::kRateLimitExceeded:  return "RATE_EXCEEDED";
        case ViolationReason::kSomeIpSdFlood:      return "SD_FLOOD";
        case ViolationReason::kMalformedFrame:     return "MALFORMED";
        case ViolationReason::kE2eViolation:       return "E2E";
        case ViolationReason::kNotInspectable:     return "NOT_INSPECTABLE";
        default:                                   return "UNKNOWN";
    }
}

/// Text in a fixed buffer. Characters that do not fit are left out.
class MessageBuilder
{
public:
    void text(const char* s) noexcept
    {
        for (; *s != '\0'; ++s)
        {
            put(*s);
        }
    }

    void hex16(uint16_t v) noexcept
    {
        text("0x");
        for (uint32_t shift = 16U; shift > 0U; shift -= 4U)
        {
            put(kHexDigits[(static_cast<uint32_t>(v) >> (shift - 4U)) & 0x0FU]);
        }
    }

    void decimal(uint32_t v) noexcept
    {
        uint32_t divisor = 1000000000U;
        while ((divisor > 1U) && ((v / divisor) == 0U))
        {
            divisor /= 10U;
        }
        for (; divisor > 0U; divisor /= 10U)
        {
            put(kHexDigits[(v / divisor) % 10U]);
        }
    }

    void address(uint32_t ipv4) noexcept
    {
        decimal(ipv4 >> 24U);
        put('.');
        decimal((ipv4 >> 16U) & 0xFFU);
        put('.');
        decimal((ipv4 >> 8U) & 0xFFU);
        put('.');
        decimal(ipv4 & 0xFFU);
    }

    const char* c_str() const noexcept { return m_text.data(); }

private:
    void put(char c) noexcept
    {
        if (m_len < (m_text.size() - 1U))
        {
            m_text[m_len] = c;
            ++m_len;
        }
    }

    std::array<char, kLogMessageLen> m_text{};
    std::size_t                      m_len{0U};
};

} // namespace

ActionEngine::ActionEngine(LogWriteFn logWrite, bool logPass) noexcept
    : m_logWrite(logWrite), m_logPass(logPass)
{
}

void ActionEngine::write(LogLevel level, ViolationReason reason, const AlertRecord& record) const noexcept
{
    if (m_logWrite == nullptr)
    {
        return;
    }
    MessageBuilder msg;
    msg.text("[IDPS] ");
    msg.text(reasonText(reason));
    msg.text(" service=");
    msg.hex16(record.serviceId);
    msg.text(" method=");
    msg.hex16(record.methodId);
    msg.text(" client=");
    msg.hex16(record.clientId);
    msg.text(" source=");
    msg.address(record.sourceIpv4);
    msg.text(" count=");
    msg.decimal(record.count);
    m_logWrite(level, msg.c_str());
}

bool ActionEngine::process(const EvalResult& result, const SomeIpHeader& hdr, uint32_t sourceIpv4,
                           uint32_t nowMs) noexcept
{
    const AlertRecord candidate{nowMs, nowMs, 1U, sourceIpv4, hdr.clientId, hdr.serviceId, hdr.methodId,
                                static_cast<uint8_t>(result.reason), 0U};
    if (result.action == ActionType::kPass)
    {
        if (m_logPass)
        {
            write(LogLevel::kInfo, result.reason, candidate);
        }
        return false;
    }

    for (std::size_t i = 0U; i < m_recordCount; ++i)
    {
        AlertRecord& r = m_records[i];
        if ((r.sourceIpv4 == candidate.sourceIpv4) && (r.clientId == candidate.clientId) &&
            (r.serviceId == candidate.serviceId) && (r.methodId == candidate.methodId) &&
            (r.violationCode == candidate.violationCode))
        {
            r.lastMs = nowMs;
            if (r.count < UINT32_MAX)
            {
                ++r.count;
            }
            r.changed = 1U;
            return true;
        }
    }

    if (m_recordCount < m_records.size())
    {
        ++m_recordCount;
    }
    else if (m_overwritten < UINT32_MAX)
    {
        ++m_overwritten;
    }
    m_records[m_next] = candidate;
    m_next            = (m_next + 1U) % m_records.size();

    if (m_newMessages < kMaxNewAlertMessagesPerSec)
    {
        ++m_newMessages;
        write(LogLevel::kError, result.reason, candidate);
    }
    return true;
}

void ActionEngine::tickSecond() noexcept
{
    for (std::size_t i = 0U; i < m_recordCount; ++i)
    {
        AlertRecord& r = m_records[i];
        if (r.changed != 0U)
        {
            r.changed = 0U;
            write(LogLevel::kError, static_cast<ViolationReason>(r.violationCode), r);
        }
    }
    m_newMessages = 0U;
}

} // namespace idps
} // namespace norxs
