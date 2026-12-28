#!/usr/bin/env python3
# SPDX-License-Identifier: LicenseRef-norxs-RI-1.0
# Copyright (c) 2026 norxs Technology LLC. All rights reserved.
"""Test of the whole agent on virtual network interfaces.

    sudo python3 tests/integration/test_agent.py build/automotive-idps-agent

Creates three network namespaces that are connected by virtual Ethernet cables:

    client  c0 ───── g0  gateway  g1 ───── s0  server
                         the agent runs here

and removes them at the end. Needs root, iproute2 and Python 3.12.
"""
import os
import re
import select
import signal
import socket
import struct
import subprocess
import sys
import tempfile
import time

ETH_P_ALL = 3
CLONE_NEWNET = 0x40000000
SO_RCVBUFFORCE = 33  # The limit of the system does not apply to root
SO_TIMESTAMPNS = 35
FRAMES_PER_ROUND = 256  # kFramesPerRound in src/IdpsAgent.cpp
PREFIX = 'idpstest-'
VCU, BMS, INVERTER = ('192.0.2.10', '192.0.2.20', '192.0.2.30')
MAC = bytes.fromhex('020000000002020000000001')


def run(*args):
    subprocess.run(args, check=True)


def ns(name, *args):
    run('ip', 'netns', 'exec', PREFIX + name, *args)


def setup():
    cleanup()
    for name in ('client', 'gateway', 'server'):
        run('ip', 'netns', 'add', PREFIX + name)
        ns(name, 'sysctl', '-qw', 'net.ipv6.conf.default.disable_ipv6=1', 'net.ipv6.conf.all.disable_ipv6=1')
    for outside, inner, gateway in (('client', 'c0', 'g0'), ('server', 's0', 'g1')):
        run('ip', 'link', 'add', inner, 'netns', PREFIX + outside, 'type', 'veth',
            'peer', 'name', gateway, 'netns', PREFIX + 'gateway')
        ns(outside, 'ip', 'link', 'set', inner, 'up')
        ns('gateway', 'ip', 'link', 'set', gateway, 'up')
    ns('server', 'ip', 'link', 'add', 'link', 's0', 'name', 's0.100', 'type', 'vlan', 'id', '100')
    ns('server', 'ip', 'link', 'set', 's0.100', 'up')
    time.sleep(0.5)


def cleanup():
    for name in ('client', 'gateway', 'server'):
        subprocess.run(['ip', 'netns', 'del', PREFIX + name], stderr=subprocess.DEVNULL)


def raw(name, interface):
    """Raw socket on an interface of another network namespace."""
    own = os.open('/proc/self/ns/net', os.O_RDONLY)
    other = os.open('/run/netns/' + PREFIX + name, os.O_RDONLY)
    try:
        os.setns(other, CLONE_NEWNET)
        s = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.htons(ETH_P_ALL))
        s.setsockopt(socket.SOL_SOCKET, SO_RCVBUFFORCE, 4 << 20)
        s.setsockopt(socket.SOL_SOCKET, SO_TIMESTAMPNS, 1)
        s.bind((interface, ETH_P_ALL))
        return s
    finally:
        os.setns(own, CLONE_NEWNET)
        os.close(own)
        os.close(other)


def crc32p4(data):
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0xC8DF352F if crc & 1 else 0)
    return crc ^ 0xFFFFFFFF


def someip(service, method, client=0x0055, kind=0, payload=b''):
    return struct.pack('>HHIHHBBBB', service, method, 8 + len(payload), client, 1, 1, 1, kind, 0) + payload


def torque(counter):
    head = struct.pack('>HHBBBB', 0x0055, 1, 1, 1, 1, 0)
    e2e = struct.pack('>HHI', len(head) + 12 + 4, counter & 0xFFFF, 0x10020010)
    value = b'\x00\x00\x01\x00'
    return someip(0x1002, 0x0010, kind=1, payload=e2e + struct.pack('>I', crc32p4(head + e2e + value)) + value)


def udp(payload, source=VCU, destination=INVERTER, port=30501, vlan=None):
    datagram = struct.pack('>HHHH', 50000, port, 8 + len(payload), 0) + payload
    ip = struct.pack('>BBHHHBBH4s4s', 0x45, 0, 20 + len(datagram), 0, 0, 64, 17, 0,
                     socket.inet_aton(source), socket.inet_aton(destination))
    tag = b'' if vlan is None else struct.pack('>HH', 0x8100, vlan)
    return MAC + tag + b'\x08\x00' + ip + datagram


def arrivals(sock, seconds=0.5):
    """All frames that arrive until the line has been quiet for the given time, each with the
    time at which the kernel received it (seconds, nanoseconds)."""
    frames = []
    while select.select([sock], [], [], seconds)[0]:
        data, ((_, _, stamp),), _, address = sock.recvmsg(4096, socket.CMSG_SPACE(16))
        if address[2] != socket.PACKET_OUTGOING:
            frames.append((struct.unpack('qq', stamp), data))
    return frames


def received(sock, seconds=0.5):
    """The same without the times."""
    return [frame for _, frame in arrivals(sock, seconds)]


class Agent:
    def __init__(self, binary, *args):
        self.log = tempfile.TemporaryFile('w+')
        self.process = subprocess.Popen(['ip', 'netns', 'exec', PREFIX + 'gateway', binary, *args],
                                        stdout=self.log, stderr=subprocess.STDOUT)
        self.wait_for('started')

    def text(self):
        self.log.seek(0)
        return self.log.read()

    def wait_for(self, text, seconds=5.0):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if text in self.text():
                return
            time.sleep(0.05)
        raise AssertionError(f'{text!r} not in the log:\n{self.text()}')

    def stop(self):
        self.process.send_signal(signal.SIGTERM)
        assert self.process.wait(timeout=3) == 0, self.text()
        return {k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', self.text().splitlines()[-1])}

    def cpu_seconds(self):
        with open(f'/proc/{self.process.pid}/stat', encoding='ascii') as f:
            fields = f.read().rsplit(')', 1)[1].split()
        return (int(fields[11]) + int(fields[12])) / os.sysconf('SC_CLK_TCK')


def test_inline(binary):
    client, server, tagged = raw('client', 'c0'), raw('server', 's0'), raw('server', 's0.100')
    agent = Agent(binary, '--inline', 'g1', 'g0')

    good = udp(torque(1))
    client.send(good)
    assert received(server) == [good], 'an accepted frame arrives once and unchanged'

    answer = udp(someip(0x1002, 0x0010, kind=0x80), INVERTER, VCU)
    server.send(answer)
    assert received(client) == [answer], 'the other direction works too'

    arp = MAC + b'\x08\x06' + bytes(28)
    client.send(arp)
    assert received(server) == [arp], 'frames without IP pass'

    received(tagged, 0.1)
    client.send(udp(torque(2), vlan=100))
    assert received(tagged) == [udp(torque(2))], 'the VLAN tag is still there'
    received(server, 0.1)

    for name, bad in (
            ('UNAUTHORISED_CALLER', udp(someip(0x1001, 0x002A, client=0x99), VCU, BMS)),
            ('UNAUTHORISED_CALLER', udp(someip(0x1001, 0x002A), '192.0.2.99', BMS)),
            ('E2E', udp(torque(2))),
            ('MALFORMED', udp(someip(0x2000, 1) + b'\x00')),
            ('MALFORMED', udp(b'')),
            ('NOT_INSPECTABLE', udp(torque(3))[:20] + b'\x20\x00' + udp(torque(3))[22:])):
        client.send(bad)
        assert received(server, 0.3) == [], f'{name} must not arrive'
        agent.wait_for(name)

    burst = [udp(torque(3 + i)) for i in range(500)]
    for frame in burst:
        client.send(frame)
    assert received(server) == burst, 'every frame of a burst arrives, in order'

    ns('gateway', 'ip', 'link', 'set', 'g0', 'down')
    time.sleep(0.5)
    ns('gateway', 'ip', 'link', 'set', 'g0', 'up')
    agent.wait_for('INTERFACE')
    time.sleep(0.5)
    received(server, 0.1)
    client.send(udp(someip(0x2000, 1)))
    assert received(server) == [udp(someip(0x2000, 1))], 'forwarding goes on after a lost link'

    before = agent.cpu_seconds()
    time.sleep(1.0)
    assert agent.cpu_seconds() - before < 0.1, 'the agent sleeps while there is no traffic'

    with open(f'/proc/{agent.process.pid}/status', encoding='ascii') as f:
        status = f.read()
    for field, value in (('CapEff', '0' * 16), ('CapPrm', '0' * 16), ('NoNewPrivs', '1')):
        assert re.search(rf'^{field}:\s+{value}$', status, re.M), f'{field} is not {value}'

    stats = agent.stop()
    assert stats['violations'] == 6 and stats['send_errors'] == 0 and stats['kernel_drops'] == 0, stats
    assert stats['forwarded'] == 1 + 1 + 1 + 1 + 500 + 1, stats


def test_monitoring(binary):
    client, server = raw('client', 'c0'), raw('server', 's0')
    agent = Agent(binary, 'g0')
    client.send(udp(torque(1)))
    for _ in range(200):
        client.send(udp(someip(0x1001, 0x002A, client=0x99), VCU, BMS))
    agent.wait_for('count=200')
    assert received(server, 0.3) == [], 'monitoring forwards nothing'
    stats = agent.stop()
    assert stats['violations'] == 200 and stats['forwarded'] == 0 and stats['someip'] == 201, stats
    assert agent.text().count('UNAUTHORISED_CALLER') <= 3, 'a flood does not fill the log'


def test_full_ring(binary):
    """The agent stands still until the ring of one interface is full, and a frame waits on the other."""
    client, server = raw('client', 'c0'), raw('server', 's0')
    agent = Agent(binary, '--inline', 'g0', 'g1')  # g0, whose ring is full, is the first one in every round
    agent.process.send_signal(signal.SIGSTOP)
    os.waitid(os.P_PID, agent.process.pid, os.WSTOPPED)
    burst = [udp(someip(0x2000, 1, payload=i.to_bytes(4) + bytes(1000))) for i in range(2000)]
    for frame in burst:
        client.send(frame)
    server.send(udp(someip(0x2000, 1, kind=0x80), INVERTER, VCU))
    time.sleep(0.2)  # The kernel hands over a block that is not full after a few milliseconds
    agent.process.send_signal(signal.SIGCONT)

    agent.wait_for('LOSS')
    (answer_time, _), = arrivals(client)
    arrived = arrivals(server)
    assert [frame for _, frame in arrived] == burst[:len(arrived)], 'the ring keeps the first frames'
    before = sum(time_ < answer_time for time_, _ in arrived)
    assert before <= FRAMES_PER_ROUND < len(arrived), f'{before} of {len(arrived)} frames before the other direction'

    stats = agent.stop()
    assert stats['kernel_drops'] == len(burst) - len(arrived) > 0, 'every lost frame is counted'
    assert stats['frames'] == stats['forwarded'] == len(arrived) + 1 and stats['send_errors'] == 0, stats


def test_wrong_use(binary):
    for args in ([], ['g0', 'g1'], ['--inline', 'g0', 'g0'], ['--cpu', 'x', 'g0'], ['--priority', '100', 'g0']):
        code = subprocess.run([binary, *args], stderr=subprocess.DEVNULL).returncode
        assert code == 2, f'{args}: {code}'
    code = subprocess.run([binary, 'no-such-if'], stderr=subprocess.DEVNULL).returncode
    assert code == 1, code


def main():
    binary = os.path.abspath(sys.argv[1])
    setup()
    try:
        for test in (test_inline, test_monitoring, test_full_ring, test_wrong_use):
            test(binary)
            print('passed', test.__name__, flush=True)
    finally:
        cleanup()


if __name__ == '__main__':
    main()
