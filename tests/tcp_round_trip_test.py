import os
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


def check_client_failure(binary, respond, expected_error):
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen()
        listener.settimeout(3)
        port = listener.getsockname()[1]
        with subprocess.Popen(
            [binary, "call", str(port), "hello", "800"],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
            env={**os.environ, "LC_ALL": "C"},
        ) as client:
            try:
                connection, _ = listener.accept()
                with connection:
                    connection.settimeout(2)
                    size, = struct.unpack("!I", receive_exactly(connection, 4))
                    if size > 1024:
                        raise RuntimeError(f"Unexpected test request size {size}")
                    receive_exactly(connection, size)
                    respond(connection)
                    _, error = client.communicate(timeout=3)
                if client.returncode != 1 or expected_error not in error:
                    raise RuntimeError(f"Expected {expected_error!r}, got {error!r}")
            finally:
                if client.poll() is None:
                    client.kill()
                    client.wait()


def send_late_response(connection):
    # Each pause is shorter than the call budget. Their sum is longer, so
    # resetting the budget after receiving the prefix would let this call succeed.
    try:
        time.sleep(0.5)
        connection.sendall(struct.pack("!I", 8))
        time.sleep(0.5)
        connection.sendall(b"\x00\x0a\x05hello")
    except (BrokenPipeError, ConnectionResetError):
        pass


def send_truncated_response(connection):
    connection.sendall(struct.pack("!I", 8) + b"\x00")
    connection.shutdown(socket.SHUT_WR)


def check_benchmark(binary, port, succeeds):
    result = subprocess.run(
        [binary, "bench", str(port), "3", "hello Krpc", "1000"],
        capture_output=True, text=True, timeout=5,
    )
    fields = dict(item.split("=", 1) for item in result.stdout.split())
    expected = {"calls": "3", "succeeded": "3", "failed": "0"} if succeeds else {
        "calls": "3", "succeeded": "0", "failed": "3",
    }
    if result.returncode != (0 if succeeds else 1):
        raise RuntimeError(f"Unexpected benchmark exit: {result.returncode} {result.stderr!r}")
    if any(fields.get(key) != value for key, value in expected.items()):
        raise RuntimeError(f"Unexpected benchmark counts: {result.stdout!r}")
    if succeeds:
        p50, p95, p99 = (float(fields[key]) for key in ("p50", "p95", "p99"))
        if (float(fields["success_rate_percent"]) != 100.0
                or not float(fields["throughput_rps"]) > 0.0
                or not float(fields["latency_ms_mean"]) >= 0.0
                or not 0.0 <= p50 <= p95 <= p99):
            raise RuntimeError(f"Unexpected benchmark metrics: {result.stdout!r}")
    elif (float(fields["success_rate_percent"]) != 0.0
          or float(fields["throughput_rps"]) != 0.0 or fields.get("latency_ms") != "n/a"):
        raise RuntimeError(f"Unexpected metrics for failed calls: {result.stdout!r}")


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
            check_benchmark(binary, port, succeeds=True)
        finally:
            if server.poll() is None:
                server.terminate()
                try:
                    server.wait(timeout=2)
                except subprocess.TimeoutExpired:
                    server.kill()
                    server.wait()


if __name__ == "__main__":
    binary = sys.argv[1]
    main(binary)
    check_client_failure(binary, send_late_response, "timed out")
    check_client_failure(binary, send_truncated_response, "closed before the full RPC response")

    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        check_benchmark(binary, reservation.getsockname()[1], succeeds=False)
