#!/usr/bin/env python3
"""Configuration model and generators for the PFE desktop GUI."""

from __future__ import annotations

import argparse
import json
import re
import sys
import uuid
from dataclasses import asdict, dataclass, field
from pathlib import Path
from typing import Any, Iterable


ANY_U16 = 65535
QOS_KEEP = 255

PROTOCOL_IDS: dict[str, int] = {
    "ANY": ANY_U16,
    "RAW": 0,
    "UART": 1,
    "SPI": 2,
    "I2C": 3,
    "CAN": 4,
    "CAN_FD": 5,
    "GPIO": 6,
    "MODBUS_RTU": 7,
    "MODBUS_TCP": 8,
    "ETHERNET": 9,
    "IPV4": 10,
    "IPV6": 11,
    "CUSTOM": 255,
}

QOS_IDS: dict[str, int] = {
    "REALTIME": 0,
    "COMMAND": 1,
    "TELEMETRY": 2,
    "BULK": 3,
    "MIRROR": 4,
    "KEEP": QOS_KEEP,
}

ROUTE_FLAG_BITS: dict[str, int] = {"DROP": 0x0001, "MIRROR": 0x0002}

HARDWARE_PROFILES: dict[str, dict[str, Any]] = {
    "raspberry-pi-5": {
        "label": "Raspberry Pi 5",
        "kind": "linux",
        "features": ["ethernet", "uart", "spi", "i2c", "gpio", "pcie"],
        "max_routes": 64,
        "max_peers": 32,
        "baud_values": [9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600],
    },
    "raspberry-pi-4": {
        "label": "Raspberry Pi 4",
        "kind": "linux",
        "features": ["ethernet", "uart", "spi", "i2c", "gpio"],
        "max_routes": 64,
        "max_peers": 32,
        "baud_values": [9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600],
    },
    "beaglebone-black": {
        "label": "BeagleBone Black",
        "kind": "linux",
        "features": ["ethernet", "uart", "spi", "i2c", "gpio", "can", "pru"],
        "max_routes": 64,
        "max_peers": 32,
        "baud_values": [9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600],
    },
    "stm32mp135": {
        "label": "STM32MP135F-DK (Cortex-A7/Linux)",
        "kind": "linux",
        "features": ["ethernet", "dual-ethernet", "uart", "spi", "i2c", "gpio", "can"],
        "max_routes": 64,
        "max_peers": 32,
        "baud_values": [9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600],
    },
    "raspberry-pi-pico-rp2040": {
        "label": "Raspberry Pi Pico (RP2040)",
        "kind": "embedded",
        "features": ["uart", "spi", "i2c", "gpio"],
        "max_routes": 8,
        "max_peers": 4,
        "baud_values": [],
    },
    "frdm-k64f": {
        "label": "NXP Freedom FRDM-K64F",
        "kind": "embedded",
        "features": ["ethernet", "uart", "spi", "i2c", "gpio", "can"],
        "max_routes": 16,
        "max_peers": 8,
        "baud_values": [115200],
    },
    "msp430fr5994-launchpad": {
        "label": "TI MSP430FR5994 LaunchPad",
        "kind": "embedded",
        "features": ["uart", "spi", "i2c", "gpio"],
        "max_routes": 4,
        "max_peers": 2,
        "baud_values": [9600],
    },
    "nexys-a7-microblaze": {
        "label": "Digilent Nexys A7 + MicroBlaze",
        "kind": "embedded",
        "features": ["uart", "spi", "i2c", "gpio", "fpga"],
        "max_routes": 16,
        "max_peers": 8,
        "baud_values": [115200],
    },
}

ALL_FEATURES = sorted(
    {feature for profile in HARDWARE_PROFILES.values() for feature in profile["features"]}
)


def _new_key() -> str:
    return uuid.uuid4().hex[:12]


def _integer(value: Any, default: int = 0) -> int:
    try:
        return int(value)
    except (TypeError, ValueError):
        return default


def _slug(text: str) -> str:
    result = re.sub(r"[^a-zA-Z0-9._-]+", "-", text.strip()).strip("-.")
    return result or "pfe-node"


def _c_string(text: str) -> str:
    return json.dumps(text, ensure_ascii=True)


def _u16(value: Any) -> int:
    if isinstance(value, str) and value.upper() in {"ANY", "*"}:
        return ANY_U16
    return _integer(value)


@dataclass
class Node:
    key: str = field(default_factory=_new_key)
    name: str = "pfe-node"
    hardware: str = "raspberry-pi-5"
    node_id: int = 1
    host: str = "127.0.0.1"
    bind: str = "0.0.0.0"
    data_port: int = 9201
    control_port: int = 9301
    serial_path: str = ""
    serial_baud: int = 115200
    serial_endpoint: int = 1
    hub_node: int = 1
    heartbeat_ms: int = 1000
    features: list[str] = field(default_factory=lambda: ["ethernet", "uart"])

    @classmethod
    def from_dict(cls, data: dict[str, Any]) -> "Node":
        fields = cls.__dataclass_fields__
        values = {name: data[name] for name in fields if name in data}
        node = cls(**values)
        for name in (
            "node_id",
            "data_port",
            "control_port",
            "serial_baud",
            "serial_endpoint",
            "hub_node",
            "heartbeat_ms",
        ):
            setattr(node, name, _integer(getattr(node, name)))
        node.features = [str(item) for item in node.features]
        return node

    @property
    def profile(self) -> dict[str, Any]:
        return HARDWARE_PROFILES.get(self.hardware, {})

    @property
    def kind(self) -> str:
        return str(self.profile.get("kind", "unknown"))


@dataclass
class Route:
    owner_node: int = 1
    route_id: int = 1
    source_node: int = ANY_U16
    source_endpoint: int = ANY_U16
    protocol: str = "ANY"
    destination_service: int = ANY_U16
    egress_node: int = 1
    egress_endpoint: int = 1
    qos_override: str = "KEEP"
    flags: list[str] = field(default_factory=list)

    @classmethod
    def from_dict(cls, data: dict[str, Any]) -> "Route":
        route = cls(**{name: data[name] for name in cls.__dataclass_fields__ if name in data})
        for name in (
            "owner_node",
            "route_id",
            "source_node",
            "source_endpoint",
            "destination_service",
            "egress_node",
            "egress_endpoint",
        ):
            setattr(route, name, _u16(getattr(route, name)))
        route.protocol = str(route.protocol).upper()
        route.qos_override = str(route.qos_override).upper()
        route.flags = [str(item).upper() for item in route.flags]
        return route

    @property
    def protocol_id(self) -> int:
        return PROTOCOL_IDS.get(self.protocol, -1)

    @property
    def qos_id(self) -> int:
        return QOS_IDS.get(self.qos_override, -1)

    @property
    def flags_value(self) -> int:
        return sum(ROUTE_FLAG_BITS.get(flag, 0) for flag in set(self.flags))


@dataclass
class Project:
    name: str = "Universal Packet Forwarding Engine"
    version: int = 1
    epoch: int = 1
    nodes: list[Node] = field(default_factory=list)
    routes: list[Route] = field(default_factory=list)

    @classmethod
    def from_dict(cls, data: dict[str, Any]) -> "Project":
        return cls(
            name=str(data.get("name", "Universal Packet Forwarding Engine")),
            version=_integer(data.get("version", 1), 1),
            epoch=_integer(data.get("epoch", 1), 1),
            nodes=[Node.from_dict(item) for item in data.get("nodes", [])],
            routes=[Route.from_dict(item) for item in data.get("routes", [])],
        )

    @classmethod
    def load(cls, path: str | Path) -> "Project":
        with Path(path).open("r", encoding="utf-8") as stream:
            return cls.from_dict(json.load(stream))

    def to_dict(self) -> dict[str, Any]:
        return {
            "name": self.name,
            "version": self.version,
            "epoch": self.epoch,
            "nodes": [asdict(node) for node in self.nodes],
            "routes": [asdict(route) for route in self.routes],
        }

    def save(self, path: str | Path) -> None:
        with Path(path).open("w", encoding="utf-8", newline="\n") as stream:
            json.dump(self.to_dict(), stream, indent=2)
            stream.write("\n")

    def node_by_id(self, node_id: int) -> Node | None:
        return next((node for node in self.nodes if node.node_id == node_id), None)

    def routes_for(self, node_id: int) -> list[Route]:
        return [route for route in self.routes if route.owner_node == node_id]

    def validate(self) -> list[str]:
        errors: list[str] = []
        if not self.name.strip():
            errors.append("Project name is required.")
        if self.epoch < 1 or self.epoch > 0xFFFFFFFF:
            errors.append("Project epoch must be 1..4294967295.")
        if not self.nodes:
            errors.append("At least one node is required.")

        names: set[str] = set()
        ids: set[int] = set()
        keys: set[str] = set()
        for node in self.nodes:
            prefix = f"Node '{node.name or node.key}'"
            if not node.key or node.key in keys:
                errors.append(f"{prefix}: key must be non-empty and unique.")
            keys.add(node.key)
            if not node.name.strip() or any(char in node.name for char in "\r\n=,"):
                errors.append(f"{prefix}: name is empty or contains a reserved character.")
            if node.name in names:
                errors.append(f"{prefix}: duplicate node name.")
            names.add(node.name)
            if node.node_id < 1 or node.node_id > 65534 or node.node_id in ids:
                errors.append(f"{prefix}: node_id must be unique and in 1..65534.")
            ids.add(node.node_id)
            profile = HARDWARE_PROFILES.get(node.hardware)
            if profile is None:
                errors.append(f"{prefix}: unsupported hardware '{node.hardware}'.")
                continue
            unsupported = sorted(set(node.features) - set(profile["features"]))
            if unsupported:
                errors.append(f"{prefix}: unsupported feature(s): {', '.join(unsupported)}.")
            if node.serial_baud < 300 or node.serial_baud > 4_000_000:
                errors.append(f"{prefix}: serial baud must be 300..4000000.")
            supported_bauds = profile.get("baud_values", [])
            if supported_bauds and node.serial_baud not in supported_bauds:
                errors.append(
                    f"{prefix}: this reference port supports baud "
                    f"{', '.join(str(value) for value in supported_bauds)}."
                )
            if node.serial_endpoint < 1 or node.serial_endpoint > 65534:
                errors.append(f"{prefix}: serial endpoint must be 1..65534.")
            if node.kind == "linux":
                if not node.host.strip() or any(char in node.host for char in "\r\n,="):
                    errors.append(f"{prefix}: deployment host is required.")
                if not node.bind.strip() or any(char in node.bind for char in "\r\n,="):
                    errors.append(f"{prefix}: bind address is required.")
                if not 1 <= node.data_port <= 65535 or not 1 <= node.control_port <= 65535:
                    errors.append(f"{prefix}: data/control ports must be 1..65535.")
                if node.data_port == node.control_port:
                    errors.append(f"{prefix}: data and control ports must differ.")
            elif node.kind == "embedded":
                if node.heartbeat_ms < 0 or node.heartbeat_ms > 86_400_000:
                    errors.append(f"{prefix}: heartbeat must be 0..86400000 ms.")
                if node.hub_node == node.node_id:
                    errors.append(f"{prefix}: hub_node cannot be the local node.")

        route_ids: set[tuple[int, int]] = set()
        route_counts: dict[int, int] = {}
        peer_sets: dict[int, set[int]] = {}
        for route in self.routes:
            prefix = f"Route {route.route_id} on node {route.owner_node}"
            owner = self.node_by_id(route.owner_node)
            egress = self.node_by_id(route.egress_node)
            if owner is None:
                errors.append(f"{prefix}: owner node does not exist.")
            if egress is None and "DROP" not in route.flags:
                errors.append(f"{prefix}: egress node does not exist.")
            key = (route.owner_node, route.route_id)
            if route.route_id < 1 or route.route_id > 65534 or key in route_ids:
                errors.append(f"{prefix}: route_id must be unique per owner and in 1..65534.")
            route_ids.add(key)
            for field_name in ("source_node", "source_endpoint", "destination_service"):
                value = getattr(route, field_name)
                if value < 0 or value > ANY_U16:
                    errors.append(f"{prefix}: {field_name} must be 0..65535.")
            if route.egress_endpoint < 0 or route.egress_endpoint > 65534:
                errors.append(f"{prefix}: egress_endpoint must be 0..65534.")
            if route.protocol not in PROTOCOL_IDS:
                errors.append(f"{prefix}: unknown protocol '{route.protocol}'.")
            if route.qos_override not in QOS_IDS:
                errors.append(f"{prefix}: unknown QoS '{route.qos_override}'.")
            unknown_flags = sorted(set(route.flags) - set(ROUTE_FLAG_BITS))
            if unknown_flags:
                errors.append(f"{prefix}: unknown flag(s): {', '.join(unknown_flags)}.")
            if owner is not None:
                route_counts[owner.node_id] = route_counts.get(owner.node_id, 0) + 1
                if route.egress_node != owner.node_id and "DROP" not in route.flags:
                    peer_sets.setdefault(owner.node_id, set()).add(route.egress_node)
                if owner.kind == "linux" and egress is not None and egress.kind == "embedded":
                    errors.append(
                        f"{prefix}: Linux cannot address an embedded node directly; "
                        "egress to the local serial endpoint and match the remote service instead."
                    )

        for node in self.nodes:
            profile = node.profile
            if route_counts.get(node.node_id, 0) > _integer(profile.get("max_routes")):
                errors.append(f"Node '{node.name}': route count exceeds its hardware limit.")
            if len(peer_sets.get(node.node_id, set())) > _integer(profile.get("max_peers")):
                errors.append(f"Node '{node.name}': peer count exceeds its hardware limit.")
            if node.kind == "embedded" and node.hub_node not in ids:
                errors.append(f"Node '{node.name}': hub_node {node.hub_node} does not exist.")
        return errors

    def require_valid(self) -> None:
        errors = self.validate()
        if errors:
            raise ValueError("\n".join(errors))

    def linux_config_text(self, node: Node) -> str:
        if node.kind != "linux":
            raise ValueError(f"{node.name} is not a Linux target")
        lines = [
            "# Generated by PFE Configurator; edit the JSON project and regenerate.",
            f"# Enabled hardware features: {', '.join(node.features) or 'none'}",
            "format=pfe-config-v1",
            f"name={node.name}",
            f"hardware={node.hardware}",
            f"node_id={node.node_id}",
            f"epoch={self.epoch}",
            f"bind={node.bind}",
            f"data_port={node.data_port}",
            f"control_port={node.control_port}",
            f"serial_path={node.serial_path}",
            f"serial_baud={node.serial_baud}",
            f"serial_endpoint={node.serial_endpoint}",
        ]
        peer_ids = {
            route.egress_node
            for route in self.routes_for(node.node_id)
            if route.egress_node != node.node_id and "DROP" not in route.flags
        }
        for peer_id in sorted(peer_ids):
            peer = self.node_by_id(peer_id)
            if peer is None or peer.kind != "linux":
                continue
            lines.append(f"peer={peer.node_id},{peer.host},{peer.data_port}")
        for route in self.routes_for(node.node_id):
            lines.append(
                "route="
                + ",".join(
                    str(value)
                    for value in (
                        route.route_id,
                        route.source_node,
                        route.source_endpoint,
                        route.protocol_id,
                        route.destination_service,
                        route.egress_node,
                        route.egress_endpoint,
                        route.qos_id,
                        route.flags_value,
                    )
                )
            )
        return "\n".join(lines) + "\n"

    def embedded_header_text(self, node: Node) -> str:
        if node.kind != "embedded":
            raise ValueError(f"{node.name} is not an embedded target")
        guard = "PFE_GENERATED_" + re.sub(r"[^A-Z0-9]", "_", node.name.upper()) + "_H"
        routes = self.routes_for(node.node_id)
        peer_ids = sorted(
            {
                route.egress_node
                for route in routes
                if route.egress_node != node.node_id and "DROP" not in route.flags
            }
        )
        lines = [
            "/* Generated by PFE Configurator. Do not hand-edit. */",
            f"#ifndef {guard}",
            f"#define {guard}",
            "",
            "#include <string.h>",
            '#include "pfe_embedded_config.h"',
            "",
            f"#define PFE_HEARTBEAT_PERIOD_MS {node.heartbeat_ms}u",
            f"#define PFE_BOARD_UART_BAUD {node.serial_baud}u",
            "",
            "static inline pfe_status_t pfe_board_build_config(pfe_node_config_t *config)",
            "{",
            "    pfe_route_t route;",
            "    pfe_status_t status;",
            "    if (config == NULL) {",
            "        return PFE_ERR_ARGUMENT;",
            "    }",
            "    pfe_config_defaults(config);",
            f"    config->node_id = {node.node_id}u;",
            f"    config->epoch = {self.epoch}u;",
            f"    config->route_table.epoch = {self.epoch}u;",
            f"    config->serial_baud = {node.serial_baud}u;",
            f"    config->serial_endpoint = {node.serial_endpoint}u;",
            f"    pfe_embedded_copy_text(config->name, sizeof(config->name), {_c_string(node.name)});",
            "    pfe_embedded_copy_text(config->hardware, sizeof(config->hardware),",
            f"                           {_c_string(node.hardware)});",
            f"    config->peer_count = {len(peer_ids)}u;",
        ]
        for index, peer_id in enumerate(peer_ids):
            lines.extend(
                [
                    f"    config->peers[{index}].node_id = {peer_id}u;",
                    f"    config->peers[{index}].data_port = 1u;",
                    f"    pfe_embedded_copy_text(config->peers[{index}].host,",
                    f"                           sizeof(config->peers[{index}].host), \"uart-link\");",
                ]
            )
        lines.append("    pfe_route_table_init(&config->route_table, config->epoch);")
        for route in routes:
            lines.extend(
                [
                    "    memset(&route, 0, sizeof(route));",
                    f"    route.route_id = {route.route_id}u;",
                    f"    route.source_node = {route.source_node}u;",
                    f"    route.source_endpoint = {route.source_endpoint}u;",
                    f"    route.protocol_id = {route.protocol_id}u;",
                    f"    route.destination_service = {route.destination_service}u;",
                    f"    route.egress_node = {route.egress_node}u;",
                    f"    route.egress_endpoint = {route.egress_endpoint}u;",
                    f"    route.qos_override = {route.qos_id}u;",
                    f"    route.flags = {route.flags_value}u;",
                    "    status = pfe_route_table_add(&config->route_table, &route);",
                    "    if (status != PFE_OK) {",
                    "        return status;",
                    "    }",
                ]
            )
        lines.extend(
            [
                "    return pfe_config_validate(config, NULL, 0u);",
                "}",
                "",
                f"#endif /* {guard} */",
                "",
            ]
        )
        return "\n".join(lines)

    def generate(self, output_directory: str | Path) -> list[Path]:
        self.require_valid()
        root = Path(output_directory)
        linux_dir = root / "linux"
        embedded_dir = root / "embedded"
        linux_dir.mkdir(parents=True, exist_ok=True)
        embedded_dir.mkdir(parents=True, exist_ok=True)
        written: list[Path] = []
        for node in self.nodes:
            if node.kind == "linux":
                target = linux_dir / f"{_slug(node.name)}.pfe"
                target.write_text(self.linux_config_text(node), encoding="utf-8", newline="\n")
            else:
                target = embedded_dir / f"{_slug(node.name)}-board_config.h"
                target.write_text(self.embedded_header_text(node), encoding="utf-8", newline="\n")
            written.append(target)
        manifest = root / "manifest.json"
        manifest.write_text(
            json.dumps(
                {
                    "project": self.name,
                    "epoch": self.epoch,
                    "generated_files": [str(path.relative_to(root)) for path in written],
                },
                indent=2,
            )
            + "\n",
            encoding="utf-8",
            newline="\n",
        )
        written.append(manifest)
        return written


def default_project() -> Project:
    nodes = [
        Node(name="pfe-rpi5-hub", hardware="raspberry-pi-5", node_id=1,
             data_port=9201, control_port=9301,
             features=["ethernet", "uart", "spi", "i2c", "gpio", "pcie"]),
        Node(name="pfe-rpi4-edge", hardware="raspberry-pi-4", node_id=2,
             data_port=9202, control_port=9302,
             features=["ethernet", "uart", "spi", "i2c", "gpio"]),
        Node(name="pfe-beaglebone", hardware="beaglebone-black", node_id=3,
             data_port=9203, control_port=9303,
             features=["ethernet", "uart", "spi", "i2c", "gpio", "can", "pru"]),
        Node(name="pfe-stm32mp135", hardware="stm32mp135", node_id=4,
             data_port=9204, control_port=9304,
             features=["ethernet", "dual-ethernet", "uart", "spi", "i2c", "gpio", "can"]),
        Node(name="pfe-frdm-k64f", hardware="frdm-k64f", node_id=20,
             host="", bind="", data_port=0, control_port=0, hub_node=1,
             features=["uart", "spi", "i2c", "gpio", "can"]),
        Node(name="pfe-rpi-pico", hardware="raspberry-pi-pico-rp2040", node_id=30,
             host="", bind="", data_port=0, control_port=0, hub_node=1,
             features=["uart", "spi", "i2c", "gpio"]),
        Node(name="pfe-msp430", hardware="msp430fr5994-launchpad", node_id=40,
             host="", bind="", data_port=0, control_port=0, hub_node=1,
             heartbeat_ms=2000, features=["uart", "spi", "i2c", "gpio"]),
        Node(name="pfe-nexys-a7", hardware="nexys-a7-microblaze", node_id=50,
             host="", bind="", data_port=0, control_port=0, hub_node=1,
             features=["uart", "gpio", "fpga"]),
    ]
    routes = [
        Route(owner_node=1, route_id=1, source_node=20, protocol="UART",
              destination_service=100, egress_node=2, egress_endpoint=1),
        Route(owner_node=2, route_id=1, source_node=20, protocol="UART",
              destination_service=100, egress_node=3, egress_endpoint=1),
        Route(owner_node=3, route_id=1, source_node=20, protocol="UART",
              destination_service=100, egress_node=4, egress_endpoint=1),
        Route(owner_node=4, route_id=1, source_node=20, protocol="UART",
              destination_service=100, egress_node=1, egress_endpoint=1),
        Route(owner_node=20, route_id=1, source_node=20, egress_node=1,
              egress_endpoint=1),
        Route(owner_node=30, route_id=1, source_node=30, egress_node=1,
              egress_endpoint=1),
        Route(owner_node=40, route_id=1, source_node=40, egress_node=1,
              egress_endpoint=1),
        Route(owner_node=50, route_id=1, source_node=50, egress_node=1,
              egress_endpoint=1),
    ]
    return Project(nodes=nodes, routes=routes)


def print_errors(errors: Iterable[str]) -> None:
    for error in errors:
        print(f"ERROR: {error}", file=sys.stderr)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Validate and generate PFE configurations")
    subparsers = parser.add_subparsers(dest="command", required=True)
    validate_parser = subparsers.add_parser("validate", help="validate a JSON project")
    validate_parser.add_argument("project")
    generate_parser = subparsers.add_parser("generate", help="generate target configurations")
    generate_parser.add_argument("project")
    generate_parser.add_argument("output")
    sample_parser = subparsers.add_parser("sample", help="write a sample JSON project")
    sample_parser.add_argument("output")
    args = parser.parse_args(argv)

    try:
        if args.command == "sample":
            default_project().save(args.output)
            print(f"Wrote {args.output}")
            return 0
        project = Project.load(args.project)
        errors = project.validate()
        if errors:
            print_errors(errors)
            return 1
        if args.command == "validate":
            print(
                f"Valid project: {len(project.nodes)} nodes, "
                f"{len(project.routes)} routes, epoch {project.epoch}"
            )
        elif args.command == "generate":
            files = project.generate(args.output)
            print(f"Generated {len(files)} files in {args.output}")
        return 0
    except (OSError, json.JSONDecodeError, ValueError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
