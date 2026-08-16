#!/usr/bin/env python3
"""Loopback smoke test for UDP forwarding and the TCP control plane."""

from __future__ import annotations

import argparse
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PROJECT_ROOT / "gui"))

from deploy import ControlClient  # noqa: E402


def available_port(sock_type: int) -> int:
    with socket.socket(socket.AF_INET, sock_type) as probe:
        probe.bind(("127.0.0.1", 0))
        return int(probe.getsockname()[1])


def configuration(data_port: int, control_port: int, receiver_port: int, epoch: int) -> str:
    return (
        "format=pfe-config-v1\n"
        "name=integration-rpi5\n"
        "hardware=raspberry-pi-5\n"
        "node_id=1\n"
        f"epoch={epoch}\n"
        "bind=127.0.0.1\n"
        f"data_port={data_port}\n"
        f"control_port={control_port}\n"
        "serial_path=\n"
        "serial_baud=115200\n"
        "serial_endpoint=1\n"
        f"peer=2,127.0.0.1,{receiver_port}\n"
        "route=1,100,7,0,42,2,9,255,0\n"
    )


def wait_for_agent(client: ControlClient, process: subprocess.Popen[str]) -> None:
    deadline = time.monotonic() + 5.0
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError(f"Agent exited early with status {process.returncode}")
        try:
            if client.ping():
                return
        except Exception:
            time.sleep(0.05)
    raise RuntimeError("Agent control port did not become ready")


def terminate(process: subprocess.Popen[str] | None) -> str:
    if process is None:
        return ""
    if process.poll() is None:
        process.terminate()
    try:
        stdout, stderr = process.communicate(timeout=2.0)
    except subprocess.TimeoutExpired:
        process.kill()
        stdout, stderr = process.communicate(timeout=2.0)
    return (stdout or "") + (stderr or "")


def run(args: argparse.Namespace) -> None:
    data_port = available_port(socket.SOCK_DGRAM)
    receiver_port = available_port(socket.SOCK_DGRAM)
    while receiver_port == data_port:
        receiver_port = available_port(socket.SOCK_DGRAM)
    control_port = available_port(socket.SOCK_STREAM)
    payload = "pfe-integration-smoke"
    receiver: subprocess.Popen[str] | None = None
    agent: subprocess.Popen[str] | None = None
    agent_log = ""
    try:
        with tempfile.TemporaryDirectory(prefix="pfe-smoke-") as temp_directory:
            config_path = Path(temp_directory) / "agent.pfe"
            config_path.write_text(
                configuration(data_port, control_port, receiver_port, 1),
                encoding="utf-8",
                newline="\n",
            )
            receiver = subprocess.Popen(
                [str(Path(args.receiver).resolve()), str(receiver_port)],
                cwd=PROJECT_ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
            )
            agent = subprocess.Popen(
                [str(Path(args.agent).resolve()), "--config", str(config_path)],
                cwd=PROJECT_ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
            )
            client = ControlClient("127.0.0.1", control_port, timeout=1.0)
            wait_for_agent(client, agent)
            subprocess.run(
                [
                    str(Path(args.sender).resolve()),
                    "127.0.0.1",
                    str(data_port),
                    "100",
                    "7",
                    "42",
                    "0",
                    "2",
                    payload,
                ],
                cwd=PROJECT_ROOT,
                check=True,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                timeout=3.0,
            )
            receiver_stdout, receiver_stderr = receiver.communicate(timeout=3.0)
            if receiver.returncode != 0:
                raise RuntimeError(f"Receiver failed: {receiver_stderr}")
            if payload.encode("utf-8").hex() not in receiver_stdout:
                raise RuntimeError(f"Forwarded payload mismatch: {receiver_stdout}")
            status = client.status()
            if int(status.get("forwarded", 0)) < 1 or int(status.get("received", 0)) < 1:
                raise RuntimeError(f"Unexpected counters: {status}")

            ready, committed = client.deploy(
                configuration(data_port, control_port, receiver_port, 2)
            )
            if ready != "READY 2" or committed != "COMMITTED":
                raise RuntimeError(f"Unexpected deployment response: {ready}; {committed}")
            if int(client.status().get("epoch", 0)) != 2:
                raise RuntimeError("Committed epoch was not activated")
    finally:
        terminate(receiver)
        agent_log = terminate(agent)
    print("Integration smoke passed: UDP forward, CRC decode, STATUS, PREPARE, COMMIT.")
    if args.verbose and agent_log:
        print(agent_log.rstrip())


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--agent", required=True)
    parser.add_argument("--sender", required=True)
    parser.add_argument("--receiver", required=True)
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args(argv)
    try:
        run(args)
        return 0
    except (OSError, RuntimeError, subprocess.SubprocessError) as exc:
        print(f"Integration smoke failed: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
