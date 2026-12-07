"""Exercise the built Qt server over loopback TCP with independent clients."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
import json
import os
from pathlib import Path
import re
import select
import socket
import struct
import subprocess
import threading
import time


def frame(kind, **fields):
    return (json.dumps({"type": kind, **fields}, ensure_ascii=False) + "\n").encode()


class Client:
    def __init__(self, port):
        self.socket = socket.create_connection(("127.0.0.1", port), timeout=5)
        self.input = bytearray()

    def send(self, kind, **fields):
        self.socket.sendall(frame(kind, **fields))

    def receive(self):
        while b"\n" not in self.input:
            incoming = self.socket.recv(65536)
            if not incoming:
                raise EOFError("server closed this connection")
            self.input.extend(incoming)
        line, _, tail = self.input.partition(b"\n")
        self.input = tail
        return json.loads(line)

    def roster(self, names):
        assert self.receive() == {"type": "roster", "names": names}

    def quiet(self):
        assert not self.input and not select.select([self.socket], [], [], 0.15)[0], \
            "received an unexpected extra frame"

    def close(self):
        self.socket.close()


def wait_until_log(path, process, pattern):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        if path.exists():
            text = path.read_text(encoding="utf-8", errors="replace")
            match = re.search(pattern, text)
            if match:
                return match
        if process.poll() is not None:
            raise RuntimeError(f"server exited with code {process.returncode}")
        time.sleep(0.05)
    raise TimeoutError(f"missing server log: {pattern}")


def run(server, log_path):
    if log_path.exists():
        raise FileExistsError(f"choose a new test log: {log_path}")
    env = os.environ.copy()
    env.setdefault("QT_QPA_PLATFORM", "offscreen")
    process = subprocess.Popen(
        [str(server), "--port", "0", "--log-file", str(log_path)],
        env=env,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.PIPE,
    )
    try:
        port = int(wait_until_log(log_path, process, r"开始监听 TCP 端口 (\d+)")[1])
        with ExitStack() as stack:
            def new_client():
                client = Client(port)
                stack.callback(client.close)
                return client

            names = ["甲", "乙", "丙"]
            clients = []
            for name in names:
                client = new_client()
                client.send("login", name=name)
                assert client.receive() == {"type": "welcome"}
                clients.append(client)
                for member in clients:
                    member.roster(names[:len(clients)])
            alice, bob, carol = clients
            print("PASS: 3 clients joined and received matching rosters")

            duplicate = new_client()
            duplicate.send("login", name="甲")
            failure = duplicate.receive()
            assert failure["type"] == "error" and "已被使用" in failure["detail"]
            assert duplicate.socket.recv(1) == b""
            print("PASS: duplicate nickname rejected without changing the roster")

            pieces = frame("broadcast", text="拆包测试")
            split = pieces.index("拆".encode()) + 1
            alice.socket.sendall(pieces[:split])
            alice.quiet()
            alice.socket.sendall(pieces[split:] + frame("broadcast", text="粘包测试"))
            for client in clients:
                assert [client.receive()["text"] for _ in range(2)] == ["拆包测试", "粘包测试"]
            print("PASS: split UTF-8 frame and coalesced frames reconstructed")

            batches = {
                name: [f"{name}-{index:03}" for index in range(60)] for name in names
            }
            barrier = threading.Barrier(len(clients))

            def send_batch(client, name):
                barrier.wait(timeout=5)
                client.socket.sendall(b"".join(
                    frame("broadcast", text=message) for message in batches[name]
                ))

            with ThreadPoolExecutor(max_workers=3) as pool:
                jobs = [pool.submit(send_batch, client, name)
                        for client, name in zip(clients, names)]
                for job in jobs:
                    job.result(timeout=6)
            expected = {(name, text) for name in names for text in batches[name]}
            deliveries = []
            for client in clients:
                received = [client.receive() for _ in range(len(expected))]
                assert all(item["type"] == "broadcast" for item in received)
                assert {(item["from"], item["text"]) for item in received} == expected
                ids = [int(item["id"]) for item in received]
                assert ids == list(range(ids[0], ids[0] + len(expected)))
                deliveries.append(received)
                client.quiet()
            assert deliveries[0] == deliveries[1] == deliveries[2]
            print("PASS: 180 simultaneous broadcasts, 540 deliveries, same order; no duplicates or gaps")

            alice.send("private", to="乙", text="仅私聊对象可见")
            first, second = alice.receive(), bob.receive()
            assert first == second and first["type"] == "private" and first["to"] == "乙"
            assert first["text"] == "仅私聊对象可见"
            carol.quiet()
            print("PASS: private message delivered only to sender and recipient")

            carol.send("logout")
            assert carol.socket.recv(1) == b""
            alice.roster(["甲", "乙"])
            bob.roster(["甲", "乙"])
            print("PASS: explicit logout updates both remaining rosters")

            linger = struct.pack("HH" if os.name == "nt" else "ii", 1, 0)
            bob.socket.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, linger)
            bob.close()
            alice.roster(["甲"])
            alice.send("broadcast", text="断线后仍可广播")
            assert alice.receive()["text"] == "断线后仍可广播"
            assert process.poll() is None
            print("PASS: abrupt TCP reset updates roster; server still broadcasts")

            rejoin = new_client()
            rejoin.send("login", name="乙")
            assert rejoin.receive() == {"type": "welcome"}
            alice.roster(["甲", "乙"])
            rejoin.roster(["甲", "乙"])
            print("PASS: disconnected nickname can reconnect")
    finally:
        if process.poll() is None:
            process.terminate()
        _, stderr = process.communicate(timeout=10)
        if stderr:
            print(stderr.decode(errors="replace"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("server", type=Path)
    parser.add_argument("log", type=Path)
    args = parser.parse_args()
    run(args.server.resolve(), args.log.resolve())
