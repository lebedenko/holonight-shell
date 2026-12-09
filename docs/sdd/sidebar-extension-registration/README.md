# Sidebar extension registration

Shell reads `${XDG_CONFIG_HOME:-$HOME/.config}/holonight/sidebar-extensions.json` when it starts. To enable a local tab, add its registration and restart Shell.

```json
[
  {
    "id": "example.tools",
    "label": "Tools",
    "icon": "applications",
    "component": "extensions/Tools.qml",
    "preferredWidth": 360,
    "enabled": true
  }
]
```

Each unique ID identifies one tab. Built-in IDs are reserved. The icon uses the same name lookup as the built-in tab icons. The component path can be absolute or relative to the manifest directory. The preferred width is optional and defaults to 360 logical pixels. A component may expose `preferredHeight` for sizing. Its Loader is active only while its tab is visible. Enable only QML that you trust to run inside the shell process.

The same registry provides the tab buttons and content sources. Built-in registration order is preserved for the shell surface's numeric tab state, and tab-to-tab navigation uses IDs. Outage Watch keeps its D-Bus client and QML component in its private project.
