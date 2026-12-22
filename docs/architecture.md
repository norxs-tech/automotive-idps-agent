# Architecture — norxs automotive-idps-agent

**Revision:** 2.0.0
**Date:** 2026-12-22
**(c) 2026 norxs Technology LLC. All rights reserved.**

---

## 1. Principles

- **Separation.** Everything between the Ethernet header and the verdict is portable and
  has no function of the operating system (library `idps_core`). Sockets, main loop and
  privileges are in the Linux part (`idps_agent`, `main.cpp`).
- **Fixed memory.** All data has its size at compile time. There is no heap allocation, no
  exception and no dynamic container. The receive ring of the kernel is mapped once.
- **Bounded work.** The steps for one frame are limited by its length and by the size of
  the policy tables.
- **What cannot be inspected is not accepted.** On a SOME/IP port, a message that the agent
  cannot read is a violation. The same holds for every IP fragment, because its ports are
  missing or incomplete.

---

## 2. Dependencies

```
main
 └── IdpsAgent
      ├── PacketCapture ── RxRing
      ├── FrameTransmitter ── InterfaceIndex
      └── FrameInspector                     idps_core, portable
           ├── EthernetDecoder
           ├── SomeIpDissector
           ├── RuleEngine
           │    ├── EvPowertrainPolicy
           │    └── E2eProfile4
           └── ActionEngine
```

---

## 3. From the Frame to the Verdict

1. **EthernetDecoder** skips up to two VLAN tags (0x8100, 0x88A8), checks the lengths of IPv4
   or IPv6 and returns the kind of packet: UDP, TCP, IPv6 with ports, other IP protocol,
   fragment, no IP, or malformed. Padding behind the IP packet does not count as payload.
2. **FrameInspector** decides by the ports whether the packet concerns SOME/IP. A UDP
   datagram over IPv4 is inspected; TCP and IPv6 on these ports are a violation; everything
   else is accepted.
3. **SomeIpDissector** reads one message after the other. Every byte of the datagram has to
   belong to a message.
4. **RuleEngine** compares each message with the policy. The first violated rule decides.
5. **ActionEngine** records a violation and writes the log message.

### Order of the rules

```
service discovery ──► number per second ──► verdict
other service
   │
   ├─ restricted method?  request:  client ID and address of the client
   │                      response: address of the server
   │                      other message types: violation
   ├─ protected request?  E2E Profile 4, no segments
   └─ limited request?    number per second
```

The sender comes first. A foreign request therefore neither moves the counter of the E2E
check nor uses up the number of permitted requests.

---

## 4. E2E Profile 4

The header has 12 bytes and stands behind the SOME/IP header. It protects the message from
the request ID on (offset 8 of the SOME/IP message).

| Bytes | Field | Check |
|-------|-------|-------|
| 0..1 | Length | equals the number of protected bytes |
| 2..3 | Counter | differs from the last accepted value by 1 to `maxDeltaCounter`, wraps at 0xFFFF |
| 4..7 | Data ID | equals the value of the policy |
| 8..11 | CRC-32P4 | polynomial 0xF4ACFB13, over everything except this field |

The reference of the counter follows accepted messages only. It expires when a window of one
second passes without an accepted message, so that a restarted sender is accepted again. An
attacker cannot trigger this while the real sender is active.

---

## 5. Records and Log

One record holds a kind of violation: source address, client ID, service, method and reason,
with first and last time and the number of occurrences (24 bytes). There are 32 records. When
all are in use, the oldest gives way, and `overwrittenRecords()` counts it.

The first occurrence is written to the log at once, with at most 32 such messages per
second. Further occurrences appear in one summary per record and second. A flood of the same
message therefore makes one line per second.

---

## 6. Linux Part

### Receive

- Socket `AF_PACKET` with `TPACKET_V3`: 64 blocks of 16 KiB per interface, mapped into the
  process. The kernel hands over a block when it is full or after 1 ms.
- The socket is created with protocol 0 and bound to its interface afterwards. Frames of
  other interfaces cannot get into the ring before that.
- `RxRing` compares every offset of the block with the size of the block. The status of a
  block is read and written with acquire and release order.
- The network interface removes the outer VLAN tag and passes it separately. `RxRing` keeps
  it with the frame.
- The number of frames that the kernel has discarded is read once per second and reported.

### In-line mode

Two interfaces, each with a receive ring and a transmitter. An accepted frame is sent on the
other interface, with its VLAN tag. Frames that this host sends itself are left out
(`PACKET_IGNORE_OUTGOING`), otherwise forwarded frames would come back. The two directions
take turns after 256 frames at most.

The main loop sleeps in `poll()` while there are no frames. It ends after `SIGTERM` or
`SIGINT` within 100 ms.

### Privileges

Opening the sockets needs `CAP_NET_RAW`, a real-time priority needs `CAP_SYS_NICE`. After the
start the process gives up all capabilities and sets `no_new_privs`. The unit in `deploy/`
runs it as a user of its own, with a read-only file system and a restricted set of system
calls.

---

## 7. Memory

| Item | Size |
|------|------|
| Receive ring, per interface (memory of the kernel) | 1 MiB |
| Program for AArch64, GCC 12.2, `-O3` | 23,859 bytes (code, constants and data) |
| Records | 768 bytes |
| Largest stack frame | 400 bytes (`main`), 176 bytes for the inspection of a frame |

---

## 8. Integration

1. Replace the values in `include/EvPowertrainPolicy.hpp` by those of the communication
   design: ports, services, clients, addresses, rates and E2E data IDs. Give a rate limit
   some reserve, since a sender at the exact limit exceeds it at the border of a window.
2. Choose the mode. Monitoring needs a mirror port of the switch. In-line mode needs two
   interfaces without IP address and bridge, with GRO and LRO switched off:

   ```bash
   ip link set dev eth0 up
   ethtool -K eth0 gro off lro off
   ```

3. Measure delay, jitter and frame loss on the target under full load, with the priority and
   the processor of the final configuration.
4. Connect the log. `LogWriteFn` receives every message with its level; `main.cpp` writes to
   standard output for journald.
5. Limit rates and bind addresses to ports in the switch as well. The agent is an additional
   barrier behind the switch.

---

*(c) 2026 norxs Technology LLC. All rights reserved.*
