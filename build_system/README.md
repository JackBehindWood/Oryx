# build_system

Oryx's build tooling is two independent pieces:

- **pyforge-build**, the project-independent CLI (`forge`), now in its own repository
  ([https://github.com/JackBehindWood/pyforge-build](https://github.com/JackBehindWood/pyforge-build)) and expected next to this checkout as `../pyforge-build`. It knows nothing about
  Oryx; everything it does is driven by `forge.toml` and Premake's own export. Its history up to the
  extraction was kept (`git subtree split`). Read its README for the CLI reference and the
  "you only pay for what you use" design motto that governs it.
- **[`oryx/`](oryx/)**: the Oryx-specific pyforge plugin: Python build/embedding options
  (`--python-*` Premake args, `PythonConfig.h`, the `.pth` file, `forge python stubs`), and the
  `[tool.oryx]` `forge.toml` schema. Loaded via `forge.toml`'s `[plugins] paths =
  ["build_system/oryx"]`; nothing in pyforge imports from here. Its own tests live in
  [`oryx/tests/`](oryx/tests/).

See [`docs/tooling.md`](../docs/tooling.md) for how the two fit together (the plugin hook
surface, `forge.toml`'s full schema) and [`CONTRIBUTING.md`](../CONTRIBUTING.md) for the uv and
pip setup instructions.
