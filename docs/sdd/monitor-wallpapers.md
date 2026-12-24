# Wallpaper resolution by connector

The exported Qt Core configuration library owns the [configuration rules](../config.md).
A sorted connector map makes equality independent of record order and gives deterministic
TOML output. Validation precedes decoding so duplicates cannot silently overwrite a path.
An explicit empty path wins over the fallback.

BackgroundManager calls BackgroundConfig::resolveImage with the screen name and Qt index
for both initial properties and refreshes. ConfigService compares complete backgrounds
after successful decoding. Existing screen-set notifications refresh surviving surfaces.
The image loader, transitions and desktop menu retain their existing contracts.

Exercise the installed library consumer, document round trips, mapping-only reload and
recovery, and resolution with reordered and missing screens. Physical acceptance covers
hotplug and session changes with two distinct images.
