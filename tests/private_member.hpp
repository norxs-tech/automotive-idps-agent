// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        private_member.hpp
 * @brief       Access of the tests to private counters. No test can count to 2^32.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#ifndef NORXS_PRIVATE_MEMBER_HPP
#define NORXS_PRIVATE_MEMBER_HPP

/// The arguments of an explicit instantiation are exempt from access control. Used in the
/// global namespace, as follows:
///
///     struct Count { using Type = int Counter::*; friend Type memberOf(Count) noexcept; };
///     template struct ExposeMember<Count, &Counter::m_count>;
///     ...
///     counter.*memberOf(Count{}) = 7;
template <typename Tag, typename Tag::Type member>
struct ExposeMember
{
    friend typename Tag::Type memberOf(Tag) noexcept { return member; }
};

#endif // NORXS_PRIVATE_MEMBER_HPP
