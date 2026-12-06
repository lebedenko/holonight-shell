# Sidebar profile refresh

SystemInfoService makes the local username available at startup. It resolves
the current account asynchronously, subscribes to AccountsService's user
`Changed` signal, and reads the profile in one bounded `GetAll` call. Requests
target the unique daemon owner, and replies from a previous owner are ignored.
A transient read failure preserves the last profile, while daemon loss restores
the local fallback.

The sidebar reloads the image on every successful profile read, including when
AccountsService rewrites the avatar under the same path. The display order is
the AccountsService full name, AccountsService username, local username, and
finally the translated “Unknown user” label.

Private-bus tests cover startup with slow and silent daemons, profile updates,
and daemon loss and recovery.
