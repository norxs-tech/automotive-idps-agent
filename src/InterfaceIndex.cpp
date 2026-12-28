// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        InterfaceIndex.cpp
 * @brief       Query of the interface index through an open socket. if_nametoindex() would
 *              need a socket of another address family, which the service unit forbids.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, Linux netdevice(7)
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "InterfaceIndex.hpp"

#include <cerrno>
#include <cstring>
#include <net/if.h>
#include <sys/ioctl.h>

namespace norxs {
namespace idps {

bool interfaceIndex(int fd, const char* ifname, int& index) noexcept
{
    ifreq             request{};
    const std::size_t len = (ifname == nullptr) ? 0U : ::strnlen(ifname, IFNAMSIZ);
    if ((len == 0U) || (len >= sizeof(request.ifr_name)))
    {
        errno = EINVAL;
        return false;
    }
    (void)std::memcpy(request.ifr_name, ifname, len);
    if (::ioctl(fd, SIOCGIFINDEX, &request) != 0)
    {
        return false;
    }
    index = request.ifr_ifindex;
    return true;
}

} // namespace idps
} // namespace norxs
