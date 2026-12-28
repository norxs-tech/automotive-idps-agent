// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        InterfaceIndex.hpp
 * @brief       Index of a network interface by its name.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, Linux netdevice(7)
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_INTERFACE_INDEX_HPP
#define NORXS_INTERFACE_INDEX_HPP

namespace norxs {
namespace idps {

/// @return false with errno if the name is empty, too long or unknown.
bool interfaceIndex(int fd, const char* ifname, int& index) noexcept;

} // namespace idps
} // namespace norxs

#endif // NORXS_INTERFACE_INDEX_HPP
