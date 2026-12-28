// SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
/**
 * =====================================================================================
 * @file        main.cpp
 * @brief       Command line of the agent. Opens the sockets, sets processor and priority,
 *              gives up all privileges and then starts with the first frame.
 * @project     automotive-idps-agent
 * @standards   AUTOSAR C++14, POSIX.1-2017, Linux capabilities(7)
 * @author      norxs-lab
 * @copyright   (c) 2026 norxs Technology LLC. All rights reserved.
 * =====================================================================================
 */

#include "IdpsAgent.hpp"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <getopt.h>
#include <linux/capability.h>
#include <sched.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace {

norxs::idps::IdpsAgent* g_agent = nullptr; // For the signal handler

extern "C" void onSignal(int)
{
    if (g_agent != nullptr)
    {
        g_agent->stop();
    }
}

/// Messages go to standard output. The service manager adds time and process.
void writeLog(norxs::idps::LogLevel level, const char* message)
{
    const char* prefix = "<6>"; // Priority prefix of journald, see sd-daemon(3)
    if (level == norxs::idps::LogLevel::kError)
    {
        prefix = "<3>";
    }
    else if (level == norxs::idps::LogLevel::kWarn)
    {
        prefix = "<4>";
    }
    (void)std::fprintf(stdout, "%s%s\n", prefix, message);
    (void)std::fflush(stdout);
}

void usage()
{
    (void)std::fputs(
        "Usage: automotive-idps-agent [options] <interface>\n"
        "  -i, --inline <interface>  forward accepted frames to and from this interface\n"
        "  -c, --cpu <number>        run on this processor only\n"
        "  -p, --priority <1-99>     real-time priority (SCHED_FIFO)\n"
        "  -v, --verbose             write a message for accepted SOME/IP messages too\n",
        stderr);
}

/// @return -1 if text is no number from low to high.
long number(const char* text, long low, long high)
{
    char* end   = nullptr;
    errno       = 0;
    const long v = std::strtol(text, &end, 10);
    return ((errno == 0) && (end != text) && (*end == '\0') && (v >= low) && (v <= high)) ? v : -1;
}

bool fail(const char* what)
{
    (void)std::fprintf(stderr, "automotive-idps-agent: %s: %s\n", what, std::strerror(errno));
    return false;
}

bool setScheduling(long cpu, long priority)
{
    if (cpu >= 0)
    {
        cpu_set_t set;
        CPU_ZERO(&set);
        CPU_SET(static_cast<unsigned long>(cpu), &set);
        if (::sched_setaffinity(0, sizeof(set), &set) != 0)
        {
            return fail("processor");
        }
    }
    if (priority > 0)
    {
        sched_param param{};
        param.sched_priority = static_cast<int>(priority);
        if (::sched_setscheduler(0, SCHED_FIFO, &param) != 0)
        {
            return fail("priority");
        }
    }
    return true;
}

/// Everything that needs a privilege has been done. The code that reads frames of the
/// network runs without any.
bool dropPrivileges()
{
    __user_cap_header_struct header{_LINUX_CAPABILITY_VERSION_3, 0};
    __user_cap_data_struct   none[_LINUX_CAPABILITY_U32S_3]{};
    if ((::prctl(PR_SET_NO_NEW_PRIVS, 1L, 0L, 0L, 0L) != 0) ||
        (::prctl(PR_CAP_AMBIENT, PR_CAP_AMBIENT_CLEAR_ALL, 0L, 0L, 0L) != 0) ||
        (::syscall(SYS_capset, &header, none) != 0))
    {
        return fail("capabilities");
    }
    return true;
}

} // namespace

int main(int argc, char* argv[])
{
    const char* peer     = nullptr;
    long        cpu      = -1;
    long        priority = 0;
    bool        verbose  = false;

    static const option kOptions[] = {{"inline", required_argument, nullptr, 'i'},
                                      {"cpu", required_argument, nullptr, 'c'},
                                      {"priority", required_argument, nullptr, 'p'},
                                      {"verbose", no_argument, nullptr, 'v'},
                                      {nullptr, 0, nullptr, 0}};
    int opt = 0;
    while ((opt = ::getopt_long(argc, argv, "i:c:p:v", kOptions, nullptr)) != -1)
    {
        bool valid = true;
        switch (opt)
        {
            case 'i': peer = optarg; break;
            case 'c': cpu = number(optarg, 0, CPU_SETSIZE - 1); valid = (cpu >= 0); break;
            case 'p': priority = number(optarg, 1, 99); valid = (priority > 0); break;
            case 'v': verbose = true; break;
            default:  valid = false; break;
        }
        if (!valid)
        {
            usage();
            return 2;
        }
    }
    // The same interface twice would send every frame back to where it came from.
    if (((argc - optind) != 1) || ((peer != nullptr) && (std::strcmp(peer, argv[optind]) == 0)))
    {
        usage();
        return 2;
    }

    static norxs::idps::IdpsAgent agent({argv[optind], peer, verbose}, &writeLog);
    g_agent = &agent;

    struct sigaction action{};
    action.sa_handler = &onSignal;
    if ((::sigaction(SIGTERM, &action, nullptr) != 0) || (::sigaction(SIGINT, &action, nullptr) != 0))
    {
        (void)fail("signals");
        return 1;
    }
    if (!agent.open())
    {
        (void)fail("network interface");
        return 1;
    }
    if ((!setScheduling(cpu, priority)) || (!dropPrivileges()))
    {
        return 1;
    }

    (void)std::fprintf(stdout, "<5>[IDPS] started, %s mode\n", (peer == nullptr) ? "monitoring" : "in-line");
    (void)std::fflush(stdout);
    const bool finished = agent.run();
    if (!finished)
    {
        (void)fail("waiting for frames");
    }

    const norxs::idps::AgentStats& s = agent.stats();
    (void)std::fprintf(stdout,
                       "<5>[IDPS] stopped, frames=%llu someip=%llu violations=%llu forwarded=%llu "
                       "send_errors=%llu kernel_drops=%llu\n",
                       static_cast<unsigned long long>(s.inspector.frames),
                       static_cast<unsigned long long>(s.inspector.someIpFrames),
                       static_cast<unsigned long long>(s.inspector.violations),
                       static_cast<unsigned long long>(s.forwarded),
                       static_cast<unsigned long long>(s.sendErrors),
                       static_cast<unsigned long long>(s.kernelDrops));
    return finished ? 0 : 1;
}
