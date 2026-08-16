#!/usr/bin/env python3
"""Tkinter configuration and deployment GUI for the PFE reference project."""

from __future__ import annotations

import json
import threading
import tkinter as tk
from dataclasses import replace
from pathlib import Path
from tkinter import filedialog, messagebox, ttk
from typing import Callable

from config_model import (
    ALL_FEATURES,
    ANY_U16,
    HARDWARE_PROFILES,
    PROTOCOL_IDS,
    QOS_IDS,
    Node,
    Project,
    Route,
    default_project,
)
from deploy import ControlClient, ControlError


def parse_number(text: str, *, allow_any: bool = False) -> int:
    value = text.strip()
    if allow_any and value.upper() in {"ANY", "*"}:
        return ANY_U16
    parsed = int(value, 0)
    if parsed < 0 or parsed > 65535:
        raise ValueError(f"'{text}' is outside 0..65535")
    return parsed


class NodeDialog(tk.Toplevel):
    def __init__(self, parent: tk.Misc, node: Node, title: str) -> None:
        super().__init__(parent)
        self.title(title)
        self.resizable(True, True)
        self.transient(parent)
        self.result: Node | None = None
        self.original_key = node.key
        self.variables = {
            "name": tk.StringVar(value=node.name),
            "hardware": tk.StringVar(value=node.hardware),
            "node_id": tk.StringVar(value=str(node.node_id)),
            "host": tk.StringVar(value=node.host),
            "bind": tk.StringVar(value=node.bind),
            "data_port": tk.StringVar(value=str(node.data_port)),
            "control_port": tk.StringVar(value=str(node.control_port)),
            "serial_path": tk.StringVar(value=node.serial_path),
            "serial_baud": tk.StringVar(value=str(node.serial_baud)),
            "serial_endpoint": tk.StringVar(value=str(node.serial_endpoint)),
            "hub_node": tk.StringVar(value=str(node.hub_node)),
            "heartbeat_ms": tk.StringVar(value=str(node.heartbeat_ms)),
        }
        self.feature_variables = {
            feature: tk.BooleanVar(value=feature in node.features) for feature in ALL_FEATURES
        }
        self.feature_buttons: dict[str, ttk.Checkbutton] = {}
        self._build()
        self.variables["hardware"].trace_add("write", lambda *_: self._sync_features())
        self._sync_features()
        self.protocol("WM_DELETE_WINDOW", self.destroy)
        self.grab_set()
        self.wait_visibility()
        self.focus_set()

    def _build(self) -> None:
        body = ttk.Frame(self, padding=12)
        body.grid(row=0, column=0, sticky="nsew")
        self.columnconfigure(0, weight=1)
        self.rowconfigure(0, weight=1)
        body.columnconfigure(1, weight=1)
        fields = [
            ("Name", "name", "entry"),
            ("Hardware", "hardware", "hardware"),
            ("Node ID", "node_id", "entry"),
            ("Deployment host", "host", "entry"),
            ("Bind address", "bind", "entry"),
            ("UDP data port", "data_port", "entry"),
            ("TCP control port", "control_port", "entry"),
            ("Serial device", "serial_path", "entry"),
            ("Serial baud", "serial_baud", "entry"),
            ("Serial endpoint", "serial_endpoint", "entry"),
            ("Hub node (embedded)", "hub_node", "entry"),
            ("Heartbeat ms", "heartbeat_ms", "entry"),
        ]
        for row, (label, name, kind) in enumerate(fields):
            ttk.Label(body, text=label).grid(row=row, column=0, sticky="w", padx=(0, 10), pady=3)
            if kind == "hardware":
                widget = ttk.Combobox(
                    body,
                    textvariable=self.variables[name],
                    values=list(HARDWARE_PROFILES),
                    state="readonly",
                    width=42,
                )
            else:
                widget = ttk.Entry(body, textvariable=self.variables[name], width=45)
            widget.grid(row=row, column=1, sticky="ew", pady=3)

        feature_frame = ttk.LabelFrame(body, text="Enabled hardware features", padding=8)
        feature_frame.grid(row=len(fields), column=0, columnspan=2, sticky="ew", pady=(10, 6))
        for index, feature in enumerate(ALL_FEATURES):
            button = ttk.Checkbutton(
                feature_frame,
                text=feature,
                variable=self.feature_variables[feature],
            )
            button.grid(row=index // 4, column=index % 4, sticky="w", padx=8, pady=2)
            self.feature_buttons[feature] = button

        ttk.Label(
            body,
            text=(
                "Linux ports are runtime settings. Embedded nodes use hub/heartbeat and "
                "receive a generated C header."
            ),
            foreground="#555555",
            wraplength=520,
        ).grid(row=len(fields) + 1, column=0, columnspan=2, sticky="w", pady=(4, 10))
        buttons = ttk.Frame(body)
        buttons.grid(row=len(fields) + 2, column=0, columnspan=2, sticky="e")
        ttk.Button(buttons, text="Cancel", command=self.destroy).pack(side="right", padx=(6, 0))
        ttk.Button(buttons, text="OK", command=self._accept).pack(side="right")

    def _sync_features(self) -> None:
        supported = set(HARDWARE_PROFILES.get(self.variables["hardware"].get(), {}).get("features", []))
        for feature, button in self.feature_buttons.items():
            if feature in supported:
                button.state(["!disabled"])
            else:
                self.feature_variables[feature].set(False)
                button.state(["disabled"])

    def _accept(self) -> None:
        try:
            self.result = Node(
                key=self.original_key,
                name=self.variables["name"].get().strip(),
                hardware=self.variables["hardware"].get(),
                node_id=parse_number(self.variables["node_id"].get()),
                host=self.variables["host"].get().strip(),
                bind=self.variables["bind"].get().strip(),
                data_port=parse_number(self.variables["data_port"].get()),
                control_port=parse_number(self.variables["control_port"].get()),
                serial_path=self.variables["serial_path"].get().strip(),
                serial_baud=int(self.variables["serial_baud"].get(), 0),
                serial_endpoint=parse_number(self.variables["serial_endpoint"].get()),
                hub_node=parse_number(self.variables["hub_node"].get()),
                heartbeat_ms=int(self.variables["heartbeat_ms"].get(), 0),
                features=[
                    feature for feature in ALL_FEATURES if self.feature_variables[feature].get()
                ],
            )
        except ValueError as exc:
            messagebox.showerror("Invalid node", str(exc), parent=self)
            return
        self.destroy()


class RouteDialog(tk.Toplevel):
    def __init__(self, parent: tk.Misc, route: Route, nodes: list[Node], title: str) -> None:
        super().__init__(parent)
        self.title(title)
        self.resizable(False, False)
        self.transient(parent)
        self.result: Route | None = None
        self.node_values = [f"{node.node_id}: {node.name}" for node in nodes]
        owner_value = next(
            (value for value in self.node_values if value.startswith(f"{route.owner_node}:")),
            str(route.owner_node),
        )
        egress_value = next(
            (value for value in self.node_values if value.startswith(f"{route.egress_node}:")),
            str(route.egress_node),
        )
        self.variables = {
            "owner": tk.StringVar(value=owner_value),
            "route_id": tk.StringVar(value=str(route.route_id)),
            "source_node": tk.StringVar(value="ANY" if route.source_node == ANY_U16 else str(route.source_node)),
            "source_endpoint": tk.StringVar(value="ANY" if route.source_endpoint == ANY_U16 else str(route.source_endpoint)),
            "protocol": tk.StringVar(value=route.protocol),
            "service": tk.StringVar(value="ANY" if route.destination_service == ANY_U16 else str(route.destination_service)),
            "egress": tk.StringVar(value=egress_value),
            "egress_endpoint": tk.StringVar(value=str(route.egress_endpoint)),
            "qos": tk.StringVar(value=route.qos_override),
        }
        self.drop = tk.BooleanVar(value="DROP" in route.flags)
        self.mirror = tk.BooleanVar(value="MIRROR" in route.flags)
        self._build()
        self.protocol("WM_DELETE_WINDOW", self.destroy)
        self.grab_set()
        self.wait_visibility()
        self.focus_set()

    def _build(self) -> None:
        body = ttk.Frame(self, padding=12)
        body.grid(sticky="nsew")
        fields = [
            ("Installed on node", "owner", "node"),
            ("Route ID", "route_id", "entry"),
            ("Match source node", "source_node", "entry"),
            ("Match source endpoint", "source_endpoint", "entry"),
            ("Match protocol", "protocol", "protocol"),
            ("Match destination service", "service", "entry"),
            ("Egress node", "egress", "node"),
            ("Egress endpoint", "egress_endpoint", "entry"),
            ("QoS override", "qos", "qos"),
        ]
        for row, (label, name, kind) in enumerate(fields):
            ttk.Label(body, text=label).grid(row=row, column=0, sticky="w", padx=(0, 10), pady=3)
            if kind == "node":
                widget = ttk.Combobox(body, textvariable=self.variables[name], values=self.node_values,
                                      state="readonly", width=34)
            elif kind == "protocol":
                widget = ttk.Combobox(body, textvariable=self.variables[name],
                                      values=list(PROTOCOL_IDS), state="readonly", width=34)
            elif kind == "qos":
                widget = ttk.Combobox(body, textvariable=self.variables[name],
                                      values=list(QOS_IDS), state="readonly", width=34)
            else:
                widget = ttk.Entry(body, textvariable=self.variables[name], width=37)
            widget.grid(row=row, column=1, sticky="ew", pady=3)
        flags = ttk.Frame(body)
        flags.grid(row=len(fields), column=0, columnspan=2, sticky="w", pady=(8, 4))
        ttk.Label(flags, text="Flags").pack(side="left", padx=(0, 10))
        ttk.Checkbutton(flags, text="DROP", variable=self.drop).pack(side="left")
        ttk.Checkbutton(flags, text="MIRROR", variable=self.mirror).pack(side="left", padx=10)
        ttk.Label(
            body,
            text="Use ANY or * for wildcard match fields.",
            foreground="#555555",
        ).grid(row=len(fields) + 1, column=0, columnspan=2, sticky="w", pady=(4, 10))
        buttons = ttk.Frame(body)
        buttons.grid(row=len(fields) + 2, column=0, columnspan=2, sticky="e")
        ttk.Button(buttons, text="Cancel", command=self.destroy).pack(side="right", padx=(6, 0))
        ttk.Button(buttons, text="OK", command=self._accept).pack(side="right")

    @staticmethod
    def _node_id(selection: str) -> int:
        return int(selection.split(":", 1)[0])

    def _accept(self) -> None:
        try:
            flags = []
            if self.drop.get():
                flags.append("DROP")
            if self.mirror.get():
                flags.append("MIRROR")
            self.result = Route(
                owner_node=self._node_id(self.variables["owner"].get()),
                route_id=parse_number(self.variables["route_id"].get()),
                source_node=parse_number(self.variables["source_node"].get(), allow_any=True),
                source_endpoint=parse_number(self.variables["source_endpoint"].get(), allow_any=True),
                protocol=self.variables["protocol"].get(),
                destination_service=parse_number(self.variables["service"].get(), allow_any=True),
                egress_node=self._node_id(self.variables["egress"].get()),
                egress_endpoint=parse_number(self.variables["egress_endpoint"].get()),
                qos_override=self.variables["qos"].get(),
                flags=flags,
            )
        except ValueError as exc:
            messagebox.showerror("Invalid route", str(exc), parent=self)
            return
        self.destroy()


class PFEConfigurator(tk.Tk):
    def __init__(self) -> None:
        super().__init__()
        self.title("Universal Packet Forwarding Engine Configurator")
        self.geometry("1180x760")
        self.minsize(900, 620)
        self.project = default_project()
        self.project_path: Path | None = None
        self.dirty = False
        self.busy = False
        self.project_name = tk.StringVar(value=self.project.name)
        self.epoch = tk.StringVar(value=str(self.project.epoch))
        self.status_text = tk.StringVar(value="Ready")
        self._build_menu()
        self._build_ui()
        self._refresh()
        self.protocol("WM_DELETE_WINDOW", self._quit)

    def _build_menu(self) -> None:
        menubar = tk.Menu(self)
        file_menu = tk.Menu(menubar, tearoff=False)
        file_menu.add_command(label="New", accelerator="Ctrl+N", command=self._new)
        file_menu.add_command(label="Open…", accelerator="Ctrl+O", command=self._open)
        file_menu.add_command(label="Save", accelerator="Ctrl+S", command=self._save)
        file_menu.add_command(label="Save As…", command=self._save_as)
        file_menu.add_separator()
        file_menu.add_command(label="Exit", command=self._quit)
        menubar.add_cascade(label="File", menu=file_menu)
        config_menu = tk.Menu(menubar, tearoff=False)
        config_menu.add_command(label="Validate", accelerator="Ctrl+Shift+V", command=self._validate)
        config_menu.add_command(label="Generate target files…", accelerator="Ctrl+G", command=self._generate)
        menubar.add_cascade(label="Configuration", menu=config_menu)
        deploy_menu = tk.Menu(menubar, tearoff=False)
        deploy_menu.add_command(label="Status of selected node", command=self._status_selected)
        deploy_menu.add_command(label="Deploy selected node", command=self._deploy_selected)
        deploy_menu.add_command(label="Two-phase deploy to all Linux nodes", command=self._deploy_all)
        menubar.add_cascade(label="Deployment", menu=deploy_menu)
        self.config(menu=menubar)
        self.bind_all("<Control-n>", lambda _event: self._new())
        self.bind_all("<Control-o>", lambda _event: self._open())
        self.bind_all("<Control-s>", lambda _event: self._save())
        self.bind_all("<Control-g>", lambda _event: self._generate())

    def _build_ui(self) -> None:
        outer = ttk.Frame(self, padding=10)
        outer.pack(fill="both", expand=True)
        header = ttk.Frame(outer)
        header.pack(fill="x", pady=(0, 8))
        ttk.Label(header, text="Project").pack(side="left")
        name_entry = ttk.Entry(header, textvariable=self.project_name, width=46)
        name_entry.pack(side="left", padx=(6, 16), fill="x", expand=True)
        ttk.Label(header, text="Route epoch").pack(side="left")
        ttk.Entry(header, textvariable=self.epoch, width=10).pack(side="left", padx=(6, 0))
        self.project_name.trace_add("write", lambda *_: self._mark_dirty())
        self.epoch.trace_add("write", lambda *_: self._mark_dirty())

        pane = ttk.Panedwindow(outer, orient="vertical")
        pane.pack(fill="both", expand=True)
        nodes_frame = ttk.LabelFrame(pane, text="Hardware nodes", padding=6)
        routes_frame = ttk.LabelFrame(pane, text="Routing policy", padding=6)
        pane.add(nodes_frame, weight=3)
        pane.add(routes_frame, weight=3)

        self.nodes_tree = ttk.Treeview(
            nodes_frame,
            columns=("id", "name", "hardware", "kind", "address", "features"),
            show="headings",
            height=8,
        )
        headings = {
            "id": ("ID", 55),
            "name": ("Name", 165),
            "hardware": ("Hardware", 210),
            "kind": ("Build", 85),
            "address": ("Host / ports", 200),
            "features": ("Enabled features", 340),
        }
        for column, (label, width) in headings.items():
            self.nodes_tree.heading(column, text=label)
            self.nodes_tree.column(column, width=width, minwidth=45, stretch=column in {"name", "hardware", "features"})
        node_scroll = ttk.Scrollbar(nodes_frame, orient="vertical", command=self.nodes_tree.yview)
        self.nodes_tree.configure(yscrollcommand=node_scroll.set)
        self.nodes_tree.pack(side="left", fill="both", expand=True)
        node_scroll.pack(side="left", fill="y")
        node_buttons = ttk.Frame(nodes_frame)
        node_buttons.pack(side="right", fill="y", padx=(8, 0))
        for text, command in (
            ("Add", self._add_node),
            ("Edit", self._edit_node),
            ("Delete", self._delete_node),
            ("Status", self._status_selected),
            ("Deploy", self._deploy_selected),
        ):
            ttk.Button(node_buttons, text=text, command=command, width=11).pack(fill="x", pady=2)
        self.nodes_tree.bind("<Double-1>", lambda _event: self._edit_node())

        self.routes_tree = ttk.Treeview(
            routes_frame,
            columns=("owner", "id", "match", "service", "egress", "qos", "flags"),
            show="headings",
            height=8,
        )
        route_headings = {
            "owner": ("Owner", 75),
            "id": ("Route", 60),
            "match": ("Source / endpoint / protocol", 280),
            "service": ("Service", 80),
            "egress": ("Egress node / endpoint", 170),
            "qos": ("QoS", 100),
            "flags": ("Flags", 100),
        }
        for column, (label, width) in route_headings.items():
            self.routes_tree.heading(column, text=label)
            self.routes_tree.column(column, width=width, minwidth=50, stretch=column in {"match", "egress"})
        route_scroll = ttk.Scrollbar(routes_frame, orient="vertical", command=self.routes_tree.yview)
        self.routes_tree.configure(yscrollcommand=route_scroll.set)
        self.routes_tree.pack(side="left", fill="both", expand=True)
        route_scroll.pack(side="left", fill="y")
        route_buttons = ttk.Frame(routes_frame)
        route_buttons.pack(side="right", fill="y", padx=(8, 0))
        for text, command in (
            ("Add", self._add_route),
            ("Edit", self._edit_route),
            ("Delete", self._delete_route),
        ):
            ttk.Button(route_buttons, text=text, command=command, width=11).pack(fill="x", pady=2)
        self.routes_tree.bind("<Double-1>", lambda _event: self._edit_route())

        log_frame = ttk.LabelFrame(outer, text="Validation and deployment log", padding=5)
        log_frame.pack(fill="both", expand=False, pady=(8, 0))
        self.log = tk.Text(log_frame, height=7, wrap="word", state="disabled", background="#101820", foreground="#e6edf3")
        self.log.pack(fill="both", expand=True)
        footer = ttk.Frame(outer)
        footer.pack(fill="x", pady=(6, 0))
        ttk.Label(footer, textvariable=self.status_text).pack(side="left")
        ttk.Button(footer, text="Generate target files…", command=self._generate).pack(side="right")
        ttk.Button(footer, text="Validate", command=self._validate).pack(side="right", padx=(0, 6))

    def _mark_dirty(self) -> None:
        if hasattr(self, "nodes_tree"):
            self.dirty = True
            self._update_title()

    def _update_title(self) -> None:
        path = self.project_path.name if self.project_path else "Untitled"
        marker = " *" if self.dirty else ""
        self.title(f"PFE Configurator — {path}{marker}")

    def _log(self, message: str) -> None:
        self.log.configure(state="normal")
        self.log.insert("end", message.rstrip() + "\n")
        self.log.see("end")
        self.log.configure(state="disabled")

    def _refresh(self) -> None:
        selected_node = self.nodes_tree.selection()[0] if self.nodes_tree.selection() else None
        self.nodes_tree.delete(*self.nodes_tree.get_children())
        for node in self.project.nodes:
            profile = node.profile
            address = (
                f"{node.host}  UDP {node.data_port} / TCP {node.control_port}"
                if node.kind == "linux"
                else f"hub {node.hub_node}; UART {node.serial_baud}"
            )
            self.nodes_tree.insert(
                "",
                "end",
                iid=node.key,
                values=(
                    node.node_id,
                    node.name,
                    profile.get("label", node.hardware),
                    node.kind,
                    address,
                    ", ".join(node.features),
                ),
            )
        if selected_node and self.nodes_tree.exists(selected_node):
            self.nodes_tree.selection_set(selected_node)
        self.routes_tree.delete(*self.routes_tree.get_children())
        for index, route in enumerate(self.project.routes):
            source = "ANY" if route.source_node == ANY_U16 else str(route.source_node)
            endpoint = "ANY" if route.source_endpoint == ANY_U16 else str(route.source_endpoint)
            service = "ANY" if route.destination_service == ANY_U16 else str(route.destination_service)
            self.routes_tree.insert(
                "",
                "end",
                iid=str(index),
                values=(
                    route.owner_node,
                    route.route_id,
                    f"{source} / {endpoint} / {route.protocol}",
                    service,
                    f"{route.egress_node} / {route.egress_endpoint}",
                    route.qos_override,
                    ", ".join(route.flags) or "—",
                ),
            )
        self.status_text.set(f"{len(self.project.nodes)} nodes · {len(self.project.routes)} routes")
        self._update_title()

    def _sync_meta(self) -> bool:
        try:
            epoch = int(self.epoch.get(), 0)
        except ValueError:
            messagebox.showerror("Invalid project", "Route epoch must be an integer.", parent=self)
            return False
        self.project.name = self.project_name.get().strip()
        self.project.epoch = epoch
        return True

    def _confirm_discard(self) -> bool:
        if not self.dirty:
            return True
        answer = messagebox.askyesnocancel(
            "Unsaved changes",
            "Save this project before continuing?",
            parent=self,
        )
        if answer is None:
            return False
        if answer:
            return self._save()
        return True

    def _new(self) -> None:
        if not self._confirm_discard():
            return
        self.project = default_project()
        self.project_path = None
        self.project_name.set(self.project.name)
        self.epoch.set(str(self.project.epoch))
        self.dirty = False
        self._refresh()
        self._log("Created a new project from the eight-board reference topology.")

    def _open(self) -> None:
        if not self._confirm_discard():
            return
        filename = filedialog.askopenfilename(
            parent=self,
            title="Open PFE project",
            filetypes=[("PFE JSON project", "*.json"), ("All files", "*")],
        )
        if not filename:
            return
        try:
            project = Project.load(filename)
        except (OSError, ValueError, json.JSONDecodeError) as exc:
            messagebox.showerror("Cannot open project", str(exc), parent=self)
            return
        self.project = project
        self.project_path = Path(filename)
        self.project_name.set(project.name)
        self.epoch.set(str(project.epoch))
        self.dirty = False
        self._refresh()
        self._log(f"Opened {filename}")

    def _save(self) -> bool:
        if not self._sync_meta():
            return False
        if self.project_path is None:
            return self._save_as()
        try:
            self.project.save(self.project_path)
        except OSError as exc:
            messagebox.showerror("Cannot save project", str(exc), parent=self)
            return False
        self.dirty = False
        self._update_title()
        self._log(f"Saved {self.project_path}")
        return True

    def _save_as(self) -> bool:
        if not self._sync_meta():
            return False
        filename = filedialog.asksaveasfilename(
            parent=self,
            title="Save PFE project",
            defaultextension=".json",
            filetypes=[("PFE JSON project", "*.json"), ("All files", "*")],
        )
        if not filename:
            return False
        self.project_path = Path(filename)
        return self._save()

    def _selected_node(self) -> Node | None:
        selection = self.nodes_tree.selection()
        if not selection:
            messagebox.showinfo("Select a node", "Select a hardware node first.", parent=self)
            return None
        key = selection[0]
        return next((node for node in self.project.nodes if node.key == key), None)

    def _add_node(self) -> None:
        next_id = max((node.node_id for node in self.project.nodes), default=0) + 1
        node = Node(name=f"pfe-node-{next_id}", node_id=min(next_id, 65534),
                    data_port=min(9000 + next_id, 65535),
                    control_port=min(9100 + next_id, 65535))
        dialog = NodeDialog(self, node, "Add hardware node")
        self.wait_window(dialog)
        if dialog.result is not None:
            self.project.nodes.append(dialog.result)
            self._mark_dirty()
            self._refresh()

    def _edit_node(self) -> None:
        node = self._selected_node()
        if node is None:
            return
        dialog = NodeDialog(self, replace(node, features=list(node.features)), "Edit hardware node")
        self.wait_window(dialog)
        if dialog.result is None:
            return
        old_id = node.node_id
        index = self.project.nodes.index(node)
        self.project.nodes[index] = dialog.result
        if dialog.result.node_id != old_id:
            for route in self.project.routes:
                if route.owner_node == old_id:
                    route.owner_node = dialog.result.node_id
                if route.source_node == old_id:
                    route.source_node = dialog.result.node_id
                if route.egress_node == old_id:
                    route.egress_node = dialog.result.node_id
            for candidate in self.project.nodes:
                if candidate.hub_node == old_id:
                    candidate.hub_node = dialog.result.node_id
        self._mark_dirty()
        self._refresh()

    def _delete_node(self) -> None:
        node = self._selected_node()
        if node is None:
            return
        if not messagebox.askyesno(
            "Delete node",
            f"Delete {node.name} and every route that references it?",
            parent=self,
        ):
            return
        self.project.nodes.remove(node)
        self.project.routes = [
            route
            for route in self.project.routes
            if route.owner_node != node.node_id
            and route.source_node != node.node_id
            and route.egress_node != node.node_id
        ]
        self._mark_dirty()
        self._refresh()

    def _selected_route_index(self) -> int | None:
        selection = self.routes_tree.selection()
        if not selection:
            messagebox.showinfo("Select a route", "Select a route first.", parent=self)
            return None
        return int(selection[0])

    def _add_route(self) -> None:
        if not self.project.nodes:
            messagebox.showerror("No nodes", "Add at least one node first.", parent=self)
            return
        selected = self.nodes_tree.selection()
        owner = self.project.nodes[0].node_id
        if selected:
            candidate = next((node for node in self.project.nodes if node.key == selected[0]), None)
            if candidate is not None:
                owner = candidate.node_id
        used = {route.route_id for route in self.project.routes_for(owner)}
        route_id = next((value for value in range(1, 65535) if value not in used), 1)
        dialog = RouteDialog(
            self,
            Route(owner_node=owner, route_id=route_id, egress_node=owner),
            self.project.nodes,
            "Add route",
        )
        self.wait_window(dialog)
        if dialog.result is not None:
            self.project.routes.append(dialog.result)
            self._mark_dirty()
            self._refresh()

    def _edit_route(self) -> None:
        index = self._selected_route_index()
        if index is None:
            return
        route = self.project.routes[index]
        dialog = RouteDialog(self, replace(route, flags=list(route.flags)), self.project.nodes, "Edit route")
        self.wait_window(dialog)
        if dialog.result is not None:
            self.project.routes[index] = dialog.result
            self._mark_dirty()
            self._refresh()

    def _delete_route(self) -> None:
        index = self._selected_route_index()
        if index is None:
            return
        route = self.project.routes[index]
        if messagebox.askyesno(
            "Delete route",
            f"Delete route {route.route_id} from node {route.owner_node}?",
            parent=self,
        ):
            del self.project.routes[index]
            self._mark_dirty()
            self._refresh()

    def _validation_errors(self) -> list[str] | None:
        if not self._sync_meta():
            return None
        return self.project.validate()

    def _validate(self) -> bool:
        errors = self._validation_errors()
        if errors is None:
            return False
        if errors:
            self._log("Validation failed:")
            for error in errors:
                self._log(f"  • {error}")
            messagebox.showerror(
                "Validation failed",
                "\n".join(errors[:12]) + ("\n…" if len(errors) > 12 else ""),
                parent=self,
            )
            return False
        message = f"Valid: {len(self.project.nodes)} nodes and {len(self.project.routes)} routes."
        self._log(message)
        messagebox.showinfo("Configuration valid", message, parent=self)
        return True

    def _generate(self) -> None:
        errors = self._validation_errors()
        if errors is None:
            return
        if errors:
            self._validate()
            return
        directory = filedialog.askdirectory(parent=self, title="Generate PFE target configurations")
        if not directory:
            return
        try:
            files = self.project.generate(directory)
        except (OSError, ValueError) as exc:
            messagebox.showerror("Generation failed", str(exc), parent=self)
            return
        self._log(f"Generated {len(files)} files in {directory}")
        messagebox.showinfo("Generation complete", f"Generated {len(files)} files in:\n{directory}", parent=self)

    def _background(self, label: str, action: Callable[[], str]) -> None:
        if self.busy:
            messagebox.showinfo("Operation in progress", "Wait for the current operation to finish.", parent=self)
            return
        self.busy = True
        self.status_text.set(label)
        self._log(label)

        def worker() -> None:
            try:
                result = action()
            except Exception as exc:  # surfaced on the UI thread
                self.after(0, lambda: self._background_done(label, None, exc))
            else:
                self.after(0, lambda: self._background_done(label, result, None))

        threading.Thread(target=worker, daemon=True).start()

    def _background_done(self, label: str, result: str | None, error: Exception | None) -> None:
        self.busy = False
        if error is not None:
            self.status_text.set("Operation failed")
            self._log(f"ERROR: {error}")
            messagebox.showerror(label, str(error), parent=self)
        else:
            self.status_text.set("Ready")
            if result:
                self._log(result)

    def _status_selected(self) -> None:
        node = self._selected_node()
        if node is None:
            return
        if node.kind != "linux":
            messagebox.showinfo(
                "Embedded target",
                "Embedded targets are observed through their Linux serial gateway.",
                parent=self,
            )
            return
        self._background(
            f"Reading status from {node.name}…",
            lambda: json.dumps(ControlClient(node.host, node.control_port).status(), indent=2, sort_keys=True),
        )

    def _deploy_selected(self) -> None:
        node = self._selected_node()
        if node is None:
            return
        if node.kind != "linux":
            messagebox.showinfo(
                "Compile-time configuration",
                "Generate the embedded C header, then rebuild and flash this target.",
                parent=self,
            )
            return
        errors = self._validation_errors()
        if errors is None or errors:
            self._validate()
            return
        if not messagebox.askyesno(
            "Deploy runtime routing",
            f"Prepare and commit epoch {self.project.epoch} on {node.name}?",
            parent=self,
        ):
            return
        config_text = self.project.linux_config_text(node)

        def action() -> str:
            ready, committed = ControlClient(node.host, node.control_port).deploy(config_text)
            return f"{node.name}: {ready}; {committed}"

        self._background(f"Deploying to {node.name}…", action)

    def _deploy_all(self) -> None:
        errors = self._validation_errors()
        if errors is None or errors:
            self._validate()
            return
        nodes = [node for node in self.project.nodes if node.kind == "linux"]
        if not nodes:
            messagebox.showinfo("No Linux nodes", "There are no runtime-deployable nodes.", parent=self)
            return
        if not messagebox.askyesno(
            "Two-phase deployment",
            f"PREPARE all {len(nodes)} Linux nodes, then COMMIT all prepared nodes?",
            parent=self,
        ):
            return

        def action() -> str:
            prepared: list[tuple[Node, ControlClient]] = []
            committed: set[int] = set()
            messages: list[str] = []
            try:
                for node in nodes:
                    client = ControlClient(node.host, node.control_port)
                    ready = client.prepare(self.project.linux_config_text(node))
                    prepared.append((node, client))
                    messages.append(f"{node.name}: {ready}")
                for node, client in prepared:
                    response = client.commit()
                    committed.add(node.node_id)
                    messages.append(f"{node.name}: {response}")
            except Exception:
                for node, client in prepared:
                    if node.node_id not in committed:
                        try:
                            client.abort()
                        except ControlError:
                            pass
                raise
            return "\n".join(messages)

        self._background(f"Deploying epoch {self.project.epoch} to all Linux nodes…", action)

    def _quit(self) -> None:
        if self._confirm_discard():
            self.destroy()


def main() -> None:
    app = PFEConfigurator()
    app.mainloop()


if __name__ == "__main__":
    main()
