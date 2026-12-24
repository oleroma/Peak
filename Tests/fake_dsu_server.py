#!/usr/bin/env python3
"""Plays a phone that turns, tilts and rolls, so the game's DSU input can be tried without one.

The motion repeats every 12 seconds: turn right and back, tilt up and back, roll right and back,
with a second of rest after each. In the game the view goes right, then up, then the body leans right.
"""
import argparse
import math
import random
import socket
import struct
import time
import zlib

VERSION, PORTS, DATA = 0x100000, 0x100001, 0x100002
CLIENT_TIMEOUT = 5.0
MOVE_SECONDS, REST_SECONDS = 3.0, 1.0
# Name, axis in a world with x right, y up and z towards the player, and the furthest angle in degrees.
MOVES = [("turn right", (0, -1, 0), 25.0), ("tilt up", (1, 0, 0), 12.0), ("roll right", (0, 0, -1), 25.0)]


def rotate(v, axis, degrees):
    s, c = math.sin(math.radians(degrees)), math.cos(math.radians(degrees))
    dot = sum(a * b for a, b in zip(v, axis))
    cross = (axis[1] * v[2] - axis[2] * v[1], axis[2] * v[0] - axis[0] * v[2], axis[0] * v[1] - axis[1] * v[0])
    return tuple(v[i] * c + cross[i] * s + axis[i] * dot * (1 - c) for i in range(3))


def motion(t, grip):
    """Gyro in deg/s and acceleration in g in the controller's own axes (x right, y up, z to the player)."""
    index, t = divmod(t, MOVE_SECONDS + REST_SECONDS)
    _, axis, size = MOVES[int(index) % len(MOVES)]
    angle = speed = 0.0
    if t < MOVE_SECONDS:
        phase = math.pi * t / MOVE_SECONDS
        angle = size * math.sin(phase) ** 2
        speed = size * math.sin(2 * phase) * math.pi / MOVE_SECONDS
    body = [rotate(rotate(v, (1, 0, 0), grip), axis, angle) for v in ((1, 0, 0), (0, 1, 0), (0, 0, 1))]
    gyro = [speed * sum(a * b for a, b in zip(axis, v)) for v in body]
    return gyro, [v[1] for v in body]


def packet(server_id, kind, payload):
    body = struct.pack("<II", server_id, kind) + payload
    head = struct.pack("<4sHH", b"DSUS", 1001, len(body) - 4)
    return head + struct.pack("<I", zlib.crc32(head + bytes(4) + body)) + body


def port_info(slot):
    # Slot 0: connected, full gyro, USB, address 1, battery full. The others are empty.
    return struct.pack("<BBBB6sB", slot, 2, 2, 1, b"\0\0\0\0\0\1", 5) if slot == 0 else struct.pack("<B10x", slot)


def data_payload(counter, time_us, gyro, accel):
    pad = struct.pack("<BI4B4B12x12x", 1, counter, 0, 0, 0, 0, 128, 128, 128, 128)
    # The wire has its own signs, see Source/Peak/Core/DsuMotion.h.
    wire = (-accel[0], -accel[1], -accel[2], gyro[0], -gyro[1], -gyro[2])
    return port_info(0) + pad + struct.pack("<Q6f", time_us, *wire)


def main():
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--port", type=int, default=26760)
    options.add_argument("--rate", type=float, default=950.0, help="packets a second")
    options.add_argument("--accel-rate", type=float, default=200.0, help="accelerometer updates a second")
    options.add_argument("--accel-timestamps", action="store_true",
                         help="advance the timestamp only with the accelerometer, as the protocol text asks")
    options.add_argument("--grip", type=float, default=30.0, help="how far the front points up, in degrees")
    args = options.parse_args()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind(("127.0.0.1", args.port))
    sock.setblocking(False)
    server_id = random.getrandbits(32)
    clients = {}
    sent = accel_step = -1
    accel, accel_time = (0, 1, 0), 0
    last_move = None
    print(f"Serving motion on 127.0.0.1:{args.port}, Ctrl+C stops", flush=True)
    start = time.perf_counter()
    while True:
        now = time.perf_counter() - start
        while True:
            try:
                request, sender = sock.recvfrom(1024)
            except BlockingIOError:
                break
            except ConnectionResetError:
                continue  # Windows: a client has gone
            if len(request) < 20 or request[:4] != b"DSUC":
                continue
            if zlib.crc32(request[:8] + bytes(4) + request[12:]) != struct.unpack_from("<I", request, 8)[0]:
                print("Request with a wrong checksum from", sender, flush=True)
                continue
            kind = struct.unpack_from("<I", request, 16)[0]
            if kind == VERSION:
                sock.sendto(packet(server_id, VERSION, struct.pack("<H", 1001)), sender)
            elif kind == PORTS and len(request) >= 24:
                count = struct.unpack_from("<i", request, 20)[0]
                for slot in request[24:24 + max(0, min(count, 4))]:
                    sock.sendto(packet(server_id, PORTS, port_info(slot) + b"\0"), sender)
            elif kind == DATA:
                if sender not in clients:
                    print("Client", sender, flush=True)
                clients[sender] = now
        clients = {client: seen for client, seen in clients.items() if now - seen < CLIENT_TIMEOUT}

        due = int(now * args.rate)
        sent = max(sent, due - int(args.rate))  # after a stall, do not replay more than a second
        while sent < due:
            sent += 1
            t = sent / args.rate
            gyro, fresh_accel = motion(t, args.grip)
            if int(t * args.accel_rate) != accel_step:
                accel_step = int(t * args.accel_rate)
                accel, accel_time = fresh_accel, int(t * 1e6)
            stamp = accel_time if args.accel_timestamps else int(t * 1e6)
            for client in clients:
                sock.sendto(packet(server_id, DATA, data_payload(sent, stamp, gyro, accel)), client)
        move = MOVES[int(now / (MOVE_SECONDS + REST_SECONDS)) % len(MOVES)][0]
        if clients and move != last_move:
            print(move, flush=True)
            last_move = move
        time.sleep(0.001)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
