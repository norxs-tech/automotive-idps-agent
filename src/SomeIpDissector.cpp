// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        SomeIpDissector.cpp
 * @brief       SOME/IP header check. A message that fails one check is not evaluated any
 *              further.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, AUTOSAR PRS SOME/IP Protocol
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "SomeIpDissector.hpp"

#include "Wire.hpp"

namespace norxs {
namespace idps {

namespace {

SomeIpMsgType decodeMsgType(uint8_t raw) noexcept
{
    switch (raw)
    {
        case 0x00U: return SomeIpMsgType::kRequest;
        case 0x01U: return SomeIpMsgType::kRequestNoReturn;
        case 0x02U: return SomeIpMsgType::kNotification;
        case 0x20U: return SomeIpMsgType::kTpRequest;
        case 0x21U: return SomeIpMsgType::kTpRequestNoReturn;
        case 0x22U: return SomeIpMsgType::kTpNotification;
        case 0x80U: return SomeIpMsgType::kResponse;
        case 0x81U: return SomeIpMsgType::kError;
        case 0xA0U: return SomeIpMsgType::kTpResponse;
        case 0xA1U: return SomeIpMsgType::kTpError;
        default:    return SomeIpMsgType::kUnknown;
    }
}

} // namespace

ParseResult SomeIpDissector::parse(const uint8_t* buffer, std::size_t len) noexcept
{
    ParseResult result{};
    if ((buffer == nullptr) || (len < kSomeIpHeaderLen))
    {
        return result;
    }

    SomeIpHeader& hdr = result.header;
    hdr.serviceId    = readU16Be(buffer);
    hdr.methodId     = readU16Be(buffer + 2);
    hdr.length       = readU32Be(buffer + 4);
    hdr.clientId     = readU16Be(buffer + 8);
    hdr.sessionId    = readU16Be(buffer + 10);
    hdr.protoVersion = buffer[12];
    hdr.ifaceVersion = buffer[13];
    hdr.msgType      = decodeMsgType(buffer[14]);
    hdr.returnCode   = buffer[15];

    // The Length field counts from the client ID on. The comparison with the bytes that
    // are left needs no addition and cannot overflow.
    const bool lengthValid = (hdr.length >= (kSomeIpHeaderLen - kSomeIpLengthOffset)) &&
                             (hdr.length <= (len - kSomeIpLengthOffset));
    if ((hdr.protoVersion != kSomeIpProtoVersion) || (hdr.msgType == SomeIpMsgType::kUnknown) ||
        (!lengthValid))
    {
        return result;
    }

    result.messageLen = kSomeIpLengthOffset + static_cast<std::size_t>(hdr.length);
    hdr.protectedPtr  = buffer + kSomeIpLengthOffset;
    hdr.payloadPtr    = buffer + kSomeIpHeaderLen;
    hdr.payloadLen    = result.messageLen - kSomeIpHeaderLen;
    result.ok         = true;
    return result;
}

} // namespace idps
} // namespace norxs
