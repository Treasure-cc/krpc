import select
import socket
import struct
import subprocess
import sys
import time


def request(method, payload):
    header = b"\x0a\x04Echo\x12" + bytes([len(method)]) + method
    header += b"\x18" + bytes([len(payload)])
    body = struct.pack("!I", len(header)) + header + payload
    return struct.pack("!I", len(body)) + body


def receive_exactly(connection, size):
    output = bytearray()
    while len(output) < size:
        data = connection.recv(size - len(output))
        if not data:
            raise RuntimeError("Connection closed before the full RPC response")
        output.extend(data)
    return bytes(output)


def receive_reply(connection):
    size, = struct.unpack("!I", receive_exactly(connection, 4))
    if size > 1024:
        raise RuntimeError(f"Unexpected test response size {size}")
    return receive_exactly(connection, size)


def wait_until_ready(server, port):
    deadline = time.monotonic() + 4
    while time.monotonic() < deadline and server.poll() is None:
        try:
            return socket.create_connection(("127.0.0.1", port), timeout=0.2)
        except ConnectionRefusedError:
            time.sleep(0.02)
    raise RuntimeError("RPC server failed to start")


def check_stream(connection):
    payload = b"\x0a\x03one"
    wire = request(b"Say", payload)
    connection.sendall(wire[:3])
    if select.select([connection], [], [], 0.05)[0]:
        raise RuntimeError("The server replied before it received a complete request")
    connection.sendall(wire[3:] + request(b"Missing", payload) + request(b"Say", b"\xff"))
    replies = [receive_reply(connection) for _ in range(3)]
    if replies != [b"\x00" + payload, b"\x01", b"\x02"]:
        raise RuntimeError(f"Unexpected responses to batched requests: {replies!r}")


def main(binary):
    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        port = reservation.getsockname()[1]

    with subprocess.Popen([binary, "server", str(port)]) as server:
        try:
            with wait_until_ready(server, port) as connection:
                check_stream(connection)
            client = subprocess.run(
                [binary, "call", str(port), "hello Krpc"],
                capture_output=True, text=True, timeout=5, check=True,
            )
            if client.stdout != "hello Krpc\n":
                raise RuntimeError(f"Unexpected Echo result: {client.stdout!r}")
        finally:
            if server.poll() is None:
                server.terminate()
                try:
                    server.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    server.kill()
                    server.wait()


if __name__ == "__main__":
    main(sys.argv[1])
