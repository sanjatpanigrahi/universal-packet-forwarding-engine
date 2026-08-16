#!/usr/bin/env python3

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(PROJECT_ROOT / "gui"))

from config_model import Project, Route  # noqa: E402


class ProjectModelTests(unittest.TestCase):
    def setUp(self) -> None:
        self.project = Project.load(PROJECT_ROOT / "config" / "example-project.json")

    def test_reference_project_is_valid(self) -> None:
        self.assertEqual([], self.project.validate())
        self.assertEqual(8, len(self.project.nodes))
        self.assertEqual(8, len(self.project.routes))

    def test_generator_emits_every_target(self) -> None:
        with tempfile.TemporaryDirectory(prefix="pfe-model-test-") as directory:
            files = self.project.generate(directory)
            self.assertEqual(9, len(files))
            root = Path(directory)
            self.assertEqual(4, len(list((root / "linux").glob("*.pfe"))))
            self.assertEqual(4, len(list((root / "embedded").glob("*.h"))))
            pico = (root / "embedded" / "pfe-rpi-pico-board_config.h").read_text(
                encoding="utf-8"
            )
            self.assertIn("PFE_BOARD_UART_BAUD 115200u", pico)
            self.assertIn("route.egress_node = 1u", pico)

    def test_linux_cannot_address_embedded_node_as_udp_peer(self) -> None:
        self.project.routes.append(
            Route(
                owner_node=1,
                route_id=2,
                source_node=1,
                egress_node=20,
                egress_endpoint=1,
            )
        )
        errors = self.project.validate()
        self.assertTrue(any("cannot address an embedded node directly" in error for error in errors))

    def test_duplicate_node_id_is_rejected(self) -> None:
        self.project.nodes[1].node_id = self.project.nodes[0].node_id
        errors = self.project.validate()
        self.assertTrue(any("node_id must be unique" in error for error in errors))


if __name__ == "__main__":
    unittest.main()
