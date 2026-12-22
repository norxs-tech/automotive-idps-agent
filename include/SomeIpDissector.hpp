// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        SomeIpDissector.hpp
 * @brief       Decodes and checks the header of one SOME/IP message in a buffer. The payload
 *              is referenced in place. A UDP datagram may hold several messages; the caller
 *              continues behind messageLen.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, AUTOSAR PRS SOME/IP Protocol
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_SOMEIP_DISSECTOR_HPP
#define NORXS_SOMEIP_DISSECTOR_HPP

#include <cstddef>
#include <cstdint>

namespace norxs {
namespace idps {

/// Header without payload.
static constexpr std::size_t kSomeIpHeaderLen = 16U;

/// Bytes in front of the part that the Length field counts.
static constexpr std::size_t kSomeIpLengthOffset = 8U;

static constexpr uint8_t kSomeIpProtoVersion = 0x01U;

/// Service ID of the SOME/IP service discovery.
static constexpr uint16_t kSomeIpSdServiceId = 0xFFFFU;

enum class SomeIpMsgType : uint8_t
{
    kRequest           = 0x00U,
    kRequestNoReturn   = 0x01U,
    kNotification      = 0x02U,
    kTpRequest         = 0x20U, ///< Segment of a request (SOME/IP-TP)
    kTpRequestNoReturn = 0x21U,
    kTpNotification    = 0x22U,
    kResponse          = 0x80U,
    kError             = 0x81U,
    kTpResponse        = 0xA0U,
    kTpError           = 0xA1U,
    kUnknown           = 0xFFU  ///< No type of the specification
};

/// Header in host byte order.
struct SomeIpHeader
{
    uint16_t       serviceId;
    uint16_t       methodId;
    uint32_t       length;       ///< Bytes from the client ID to the end of the message
    uint16_t       clientId;
    uint16_t       sessionId;
    uint8_t        protoVersion;
    uint8_t        ifaceVersion;
    SomeIpMsgType  msgType;
    uint8_t        returnCode;
    const uint8_t* protectedPtr; ///< First byte that the Length field counts
    const uint8_t* payloadPtr;   ///< First byte behind the header
    std::size_t    payloadLen;
};

struct ParseResult
{
    SomeIpHeader header;     ///< With ok == false only for a report: the fields as received,
                             ///  or zero if there are fewer than 16 bytes
    std::size_t  messageLen; ///< Length of the message, 0 if ok == false
    bool         ok;
};

class SomeIpDissector
{
public:
    /**
     * @param buffer  First byte of the header. The result refers to this memory.
     * @param len     Bytes up to the end of the datagram.
     * @return ok if the protocol version and the message type are known and the message
     *         ends within the buffer.
     */
    static ParseResult parse(const uint8_t* buffer, std::size_t len) noexcept;

    SomeIpDissector()  = delete;
    ~SomeIpDissector() = delete;
};

} // namespace idps
} // namespace norxs

#endif // NORXS_SOMEIP_DISSECTOR_HPP
