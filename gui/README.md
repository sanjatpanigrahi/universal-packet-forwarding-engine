# PFE Configurator

The GUI uses Python 3 and Tkinter only—no pip packages are required.

```bash
python3 gui/pfe_gui.py
```

It edits the JSON project model, validates hardware constraints, generates Linux `.pfe` files and embedded `board_config.h` files, queries live Linux status, and stages/commits route-policy updates.

Command-line equivalents:

```bash
python3 gui/config_model.py validate config/example-project.json
python3 gui/config_model.py generate config/example-project.json generated
python3 gui/deploy.py HOST CONTROL_PORT status
python3 gui/deploy.py HOST CONTROL_PORT deploy generated/linux/NODE.pfe
```

Runtime deployment intentionally refuses listener, node-ID, serial-device, and baud changes. Restart the Linux agent after installing those changes. Embedded target changes always require rebuild/flash.

See the project [User Manual](../docs/USER_MANUAL.md) for field semantics and deployment safety.
