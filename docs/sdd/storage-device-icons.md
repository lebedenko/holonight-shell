# Removable storage classification and icons

This decision supersedes the icon and classification sections of the storage topbar widget design. The shell must represent available hardware evidence consistently and continue to work with existing storage and Qt packages.

## Device evidence

StorageService classifies a drive snapshot without querying the theme. Both the translated subtitle and the icon use that result. The bus is a separate uppercase subtitle prefix. A thumb drive on USB reads “USB · Flash drive”. Model strings, filesystems, capacity and a USB bus alone cannot identify a stick.

1. The optical flag or an exact documented [UDisks Drive](https://storaged.org/doc/udisks2-api/latest/gdbus-org.freedesktop.UDisks2.Drive.html) optical token in either media field wins. This also permits a drive-only row for removable, present media without a visible filesystem. Existing row, ignored-volume and infrastructure checks still suppress that row.
2. An explicit thumb token in either field wins over ordinary flash and rotation evidence.
3. Use inserted media for card and floppy subtypes. When absent, consider compatible formats. SD, SDHC, SDXC, SDIO and SD combo count as one family. MMC, CompactFlash, Memory Stick and SmartMedia are separate. Multiple card families or undifferentiated flash use generic flash presentation. Floppy, Zip and Jaz share a glyph with distinct descriptions.
4. Positive RPM and -1 (rotating at unknown speed) mean hard disk on every bus. Zero means solid state. Missing or other negative values leave the device unidentified.

No changes to volume eligibility, operations, notifications or count semantics are required.

## Theme contract

QML calls statusIconName() for the topbar (also forwarded to the tooltip), popup hero and muted 48-unit empty graphic. The 22-unit header calls driveIconName(driveId). All use semantic HnIcon. Observe the active and fallback HolonightTheme settings on every lookup and the service count notification on drive metadata lookups, even when the numeric count stays unchanged. Keep existing delegates and expansion state.

Try exact theme names in order. A non-null QIcon alone can represent a shorter name that the semantic renderer cannot load. Prefer symbolic forms followed by the base unless specified below.

| Use | Ordered bases |
| --- | --- |
| Status | removable-devices (base first), device-notifier, drive-removable-media |
| Thumb | drive-removable, drive-removable-media-usb-pendrive, drive-removable-media |
| SSD | drive-ssd, drive-harddisk-solidstate, drive-harddisk |
| HDD | drive-harddisk |
| Optical | drive-optical, media-optical |
| SD and MMC | media-flash-sd-mmc, media-flash |
| Memory Stick | media-flash-memory-stick, media-flash |
| SmartMedia | media-flash-smart-media (base first), media-flash |
| Other flash including CompactFlash | media-flash |
| Floppy family | media-floppy |

Unknown drives, missing records and exhausted device lists try drive-removable-media-symbolic then drive-removable-media. Leave the header icon empty if neither exists. Reserve the notifier for status surfaces. No theme identity or file path is required. This preserves native HoloNight graphics and lets Breeze omit SSD art.

## Acceptance

Exercise metadata-only changes and isolated theme swaps with the storage service and QML tests. Check topbar, tooltip, hero, muted empty state, drive headers and semantic loading. Run the opt-in QmlSmoke.DISABLED_StorageInstalledThemes test with --gtest_also_run_disabled_tests on a host with the complete matrix. At 22, 24, 32 and 48 logical pixels expect nonblank rendering, native HoloNight status and SSD in both variants, notifier and SSD in all three Papirus variants, notifier and hard disk in both Breeze variants, and generic removable media and SSD in Adwaita. On a live compositor switch themes with the popup open, then remove the last drive and check the empty state.
