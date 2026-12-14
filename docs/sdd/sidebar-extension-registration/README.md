# Sidebar extension registration

Shell reads `${XDG_CONFIG_HOME:-$HOME/.config}/holonight/sidebar-extensions.json` when it starts. To enable a local tab, add its registration and restart Shell.

```json
[
  {
    "id": "example.tools",
    "label": "Tools",
    "icon": "applications",
    "iconSource": "extensions/tools.svg",
    "component": "extensions/Tools.qml",
    "enabled": true
  }
]
```

Each unique ID identifies one tab. Built-in IDs are reserved. The optional `iconSource` accepts an absolute local SVG path or a path relative to the manifest directory. Shell renders symbolic SVG artwork at 24 logical pixels using the sidebar foreground for the current selection state. The required `icon` uses the built-in icon lookup and serves as the fallback when artwork is absent, invalid, or fails to render. Older Shell builds use `icon`. The component path can be absolute or relative to the manifest directory. Shell gives the extension the drawer’s fixed title and page viewport. Legacy manifest `preferredWidth` fields are accepted and ignored. For a legacy page with `preferredHeight`, Shell uses that height for the scroll extent. New pages can use `implicitHeight` for their natural scroll extent. The Loader shows progress or errors inside the viewport and unloads the page when it is no longer displayed. Enable only QML that you trust to run inside the shell process.

Enabled extensions start pinned in manifest order. **More** lists unpinned and space-constrained pages and provides pinning and reordering controls. Shell saves those choices by extension ID in `holonight/shell-preferences.ini` under the XDG configuration directory. Custom artwork and page IDs are independent of pinning and order.

Use `holonight-shell --open-sidebar [tab-id]` from extensions, scripts, or
keybindings. An omitted, unknown, disabled, or retired `media` ID opens
Overview. A registered ID selects its tab, including when the sidebar is already
open. The command targets the focused monitor and falls back to the primary
monitor when focus is unavailable. It exits with an error if it cannot connect
to the running shell.
