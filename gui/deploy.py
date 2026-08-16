#!/usr/bin/env python3
"""Small client for the PFE Linux agent control protocol."""

from __future__ import annotations

import argparse
import json
import socket
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Any


class ControlError(RuntimeError):
    """Raised when an agent rejects or fails a control operation."""


@dataclass
class ControlClient:
    host: str
    port: int
    timeout: float = 3.0

    def _exchange(self, request: bytes) -> str:
        try:
            with socket.create_connection((self.host, self.port), self.timeout) as connection:
                connection.settimeout(self.timeout)
                connection.sendall(request)
                response = bytearray()
                while len(response) < 65_536:
                    chunk = connection.recv(4096)
                    if not chunk:
                        break
                    response.extend(chunk)
                    if b"\n" in chunk:
                        break
        except (OSError, TimeoutError) as exc:
            raise ControlError(f"Cannot reach {self.host}:{self.port}: {exc}") from exc
        if not response:
            raise ControlError("Agent closed the connection without a response")
        return response.decode("utf-8", errors="replace").strip()

    def command(self, command: str) -> str:
        if "\n" in command or "\r" in command:
            raise ValueError("Control command must be one line")
        response = self._exchange(command.encode("ascii") + b"\n")
        if response.startswith("ERROR"):
            raise ControlError(response)
        return response

    def ping(self) -> bool:
        return self.command("PING") == "PONG"

    def status(self) -> dict[str, Any]:
        response = self.command("STATUS")
        try:
            parsed = json.loads(response)
        except json.JSONDecodeError as exc:
            raise ControlError(f"Invalid STATUS response: {response}") from exc
        if not isinstance(parsed, dict):
            raise ControlError("STATUS response was not a JSON object")
        return parsed

    def prepare(self, config_text: str) -> str:
        payload = config_text.encode("utf-8")
        request = f"PREPARE {len(payload)}\n".encode("ascii") + payload
        response = self._exchange(request)
        if not response.startswith("READY "):
            raise ControlError(response)
        return response

    def commit(self) -> str:
        response = self.command("COMMIT")
        if response != "COMMITTED":
            raise ControlError(response)
        return response

    def abort(self) -> str:
        return self.command("ABORT")

    def deploy(self, config_text: str) -> tuple[str, str]:
        prepared = False
        try:
            ready = self.prepare(config_text)
            prepared = True
            committed = self.commit()
            return ready, committed
        except Exception:
            if prepared:
                try:
                    self.abort()
                except ControlError:
                    pass
            raise


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Control a running PFE Linux agent")
    parser.add_argument("host")
    parser.add_argument("port", type=int)
    subparsers = parser.add_subparsers(dest="command", required=True)
    subparsers.add_parser("ping")
    subparsers.add_parser("status")
    deploy_parser = subparsers.add_parser("deploy")
    deploy_parser.add_argument("config")
    args = parser.parse_args(argv)
    client = ControlClient(args.host, args.port)
    try:
        if args.command == "ping":
            print("PONG" if client.ping() else "Unexpected response")
        elif args.command == "status":
            print(json.dumps(client.status(), indent=2, sort_keys=True))
        elif args.command == "deploy":
            config_text = Path(args.config).read_text(encoding="utf-8")
            ready, committed = client.deploy(config_text)
            print(ready)
            print(committed)
        return 0
    except (ControlError, OSError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
