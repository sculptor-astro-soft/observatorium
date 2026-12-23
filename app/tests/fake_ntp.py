#!/usr/bin/env python3
"""Un servidor NTP de mentira, para probar la comprobación del reloj sin red:

    tests/fake_ntp.py PUERTO [DESVÍO_s] [DEMORA_s]
    OBSERVATORIUM_NTP=127.0.0.1:PUERTO ./observatorium --clock

Contesta la hora de esta PC más DESVÍO, con DEMORA en cada sentido."""
import socket, struct, sys, time
port = int(sys.argv[1]); off = float(sys.argv[2]) if len(sys.argv) > 2 else 0; lag = float(sys.argv[3]) if len(sys.argv) > 3 else 0
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(('127.0.0.1', port))


def ts(t):
    t += 2208988800
    return struct.pack('>II', int(t) & 0xFFFFFFFF, int((t % 1) * 2 ** 32))


while True:
    q, a = s.recvfrom(64)
    time.sleep(lag)
    t = time.time() + off
    r = bytes([0x1C, 2, 6, 0xEC]) + bytes(20) + q[40:48] + ts(t) + ts(t)
    time.sleep(lag)
    s.sendto(r, a)
