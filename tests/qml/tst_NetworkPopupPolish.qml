import QtQuick
import QtTest
import Holonight.Core
import Holonight.Controls

import HolonightShell

import "../../apps/shell/qml/Popups/Network/NetworkIcons.js" as NetworkIcons

TestCase {
  id: root

  name: "NetworkPopupPolish"
  when: windowShown
  width: 640
  height: 800
  visible: true

  function cleanup() {
    NetworkService.type = 1
    NetworkService.finishScan("")
    NetworkService.setWifiEnabled(true)
    mouseMove(root, 1, 1)
  }

  Component {
    id: contentComponent

    NetworkPopupContent {
      width: 560
      height: 760
    }
  }

  Component {
    id: actionsComponent

    NetworkActionRow {
      width: 560
      height: 134
    }
  }

  function test_connection_icons() {
    const network = { available: true, online: true, type: 2, strength: 0 }
    compare(NetworkIcons.current(network), "network-wired-connected")
    network.type = 1
    for (const [strength, tier] of [[25, "very-weak"], [26, "weak"], [50, "weak"],
                                    [51, "good"], [75, "good"], [76, "excellent"]]) {
      network.strength = strength
      compare(NetworkIcons.current(network), "network-wireless-" + tier)
    }
    network.type = 0
    compare(NetworkIcons.current(network), "network-wireless-disconnected")
    network.type = 2
    network.online = false
    compare(NetworkIcons.current(network), "network-wireless-disconnected")

    const content = createTemporaryObject(contentComponent, root)
    const icon = findChild(content, "currentNetworkIcon")
    try {
      compare(content.headerItem.iconSource, "network-wireless-excellent")
      compare(icon.name, content.headerItem.iconSource)
      TopbarTestSeed.setNetworkAvailable(false)
      compare(content.headerItem.iconSource, "network-wireless-disconnected")
      compare(icon.name, content.headerItem.iconSource)
    } finally {
      TopbarTestSeed.setNetworkAvailable(true)
    }
  }

  function test_ethernet_and_wifi_layouts() {
    const popup = createTemporaryObject(contentComponent, root)
    const stats = findChild(popup, "connectionStats")
    const signal = findChild(popup, "signalGroup")
    const subtitle = findChild(popup, "connectionSubtitle")
    waitForRendering(popup)
    const width = popup.implicitWidth
    const wifiTextWidth = subtitle.width
    compare(stats.visibleChildren.length, 3)
    compare(stats.children[2].value, "5 GHz")
    verify(signal.visible)
    compare(findChild(popup, "signalPercent").text, "82%")
    compare(subtitle.text, "Connected · 5 GHz · VPN secured")

    NetworkService.type = 2
    tryVerify(() => subtitle.width > wifiTextWidth)
    compare(popup.implicitWidth, width)
    compare(stats.visibleChildren.length, 2)
    compare(stats.children[0].label, "IP ADDRESS")
    compare(stats.children[1].label, "LINK SPEED")
    verify(Math.abs(stats.children[0].width - stats.children[1].width) * popup.dpr <= 1.001)
    verify(!signal.visible)
    compare(subtitle.text, "Ethernet, VPN secured")
    compare(findChild(popup, "currentNetworkIcon").name, "network-wired-connected")

    popup.width = 300
    tryVerify(() => stats.children[1].y > stats.children[0].y)
    compare(stats.children[0].width, stats.width)
    NetworkService.type = 1
    compare(popup.implicitWidth, width)
    compare(stats.visibleChildren.length, 3)
    verify(signal.visible)
  }

  function test_physical_stat_columns() {
    const popup = createTemporaryObject(contentComponent, root, {x: 3})
    const stats = findChild(popup, "connectionStats")
    const dpr = popup.dpr
    for (const type of [1, 2, 1]) {
      NetworkService.type = type
      for (const width of [560, 561, 562, 563]) {
        popup.width = width
        tryCompare(stats, "width", width)
        const tiles = stats.visibleChildren
        compare(tiles.length, type === 1 ? 3 : 2)
        let previous = Math.round(stats.mapToItem(null, 0, 0).x * dpr)
        const widths = []
        for (const tile of tiles) {
          compare(tile.y, 0)
          const left = tile.mapToItem(null, 0, 0).x * dpr
          fuzzyCompare(left, previous, 0.001)
          const pixels = tile.width * dpr
          fuzzyCompare(pixels, Math.round(pixels), 0.001)
          widths.push(Math.round(pixels))
          previous = left + pixels + 8 * dpr
        }
        verify(Math.max(...widths) - Math.min(...widths) <= 1)
        fuzzyCompare(previous - 8 * dpr, Math.round(stats.mapToItem(null, width, 0).x * dpr), 0.001)
      }
    }
  }

  function test_scan_feedback() {
    const popup = createTemporaryObject(contentComponent, root)
    const button = findChild(popup, "rescanButton")
    const icon = findChild(popup, "rescanIcon")
    const label = findChild(popup, "rescanLabel")
    const error = findChild(popup, "networkError")
    waitForRendering(popup)
    const width = button.width
    compare(label.text, "Rescan")
    verify(button.enabled)
    mouseMove(button)
    tryCompare(icon, "iconColor", HoloniightPalette.accentCyan)
    for (const message of ["", "Wi-Fi scan request failed", "Wi-Fi scan timed out"]) {
      mouseClick(button)
      verify(!button.enabled)
      compare(label.text, "Scanning…")
      mouseMove(root, 1, 1)
      tryVerify(() => icon.rotation > 0 && icon.rotation < 360)
      compare(label.rotation, 0)
      compare(label.color, HoloniightPalette.accentCyan)
      compare(icon.iconColor, label.color)
      compare(button.width, width)
      verify(!error.visible)
      NetworkService.finishScan(message)
      tryCompare(icon, "rotation", 0)
      compare(label.text, "Rescan")
      compare(error.visible, message.length > 0)
      compare(error.text, message)
      verify(button.enabled)
    }
    NetworkService.setWifiEnabled(false)
    verify(!button.enabled)
    verify(button.opacity < 1)
    compare(icon.iconColor, HoloniightPalette.textSecondary)
  }

  function test_disclosure_tracks_details() {
    const popup = createTemporaryObject(contentComponent, root)
    const info = findChild(popup, "networkInfoAction")
    const settings = findChild(popup, "networkSettingsAction")
    const details = findChild(popup, "connectionDetails")
    waitForRendering(popup)
    for (const action of [info, settings]) {
      compare(action.leadingContentAlignment, Qt.AlignVCenter)
      verify(action.trailingItem instanceof HnIcon)
      compare(action.trailingItem.name, "chevron-right")
      compare(action.trailingItem.normalColor, action.secondaryForeground)
    }
    for (const open of [true, false, true, false]) {
      info.clicked()
      compare(details.visible, open)
      compare(details.text, "Connection: Test Wi-Fi\nIPv4: 192.0.2.10")
      compare(info.trailingItem.name, open ? "chevron-down" : "chevron-right")
      compare(settings.trailingItem.name, "chevron-right")
    }
  }

  function test_rescan_uses_secondary_resting_emphasis() {
    const content = createTemporaryObject(contentComponent, root)
    verify(content)

    compare(findChild(content, "rescanIcon").iconColor, HoloniightPalette.textSecondary)
    compare(findChild(content, "rescanLabel").color, HoloniightPalette.textSecondary)
  }

  function test_current_connection_separator_keeps_pixel_height() {
    const content = createTemporaryObject(contentComponent, root)
    verify(content)

    const separator = findChild(content, "currentConnectionSeparator")
    verify(separator)
    verify(separator.height >= 1)
    compare(separator.color.a, content.sectionSeparatorOpacity)
  }

  function test_actions_use_shared_delegates_and_preserve_signals() {
    const actions = createTemporaryObject(actionsComponent, root)
    verify(actions)

    const settingsAction = findChild(actions, "networkSettingsAction")
    const infoAction = findChild(actions, "networkInfoAction")
    verify(settingsAction)
    verify(infoAction)
    verify(settingsAction instanceof HnActionDelegate)
    verify(infoAction instanceof HnActionDelegate)
    for (const action of [settingsAction, infoAction]) {
      const icon = action.leadingItem
      verify(icon instanceof HnIcon)
      tryCompare(icon.children[0], "status", Image.Ready)
      verify(!icon.hasError)
    }
    compare(infoAction.enabled, true)

    const settingsSpy = signalSpy.createObject(actions,
                                               { "target": actions, "signalName": "settingsRequested" })
    const infoSpy = signalSpy.createObject(actions,
                                           { "target": actions, "signalName": "infoRequested" })
    settingsAction.clicked()
    infoAction.clicked()
    compare(settingsSpy.count, 1)
    compare(infoSpy.count, 1)
  }

  Component {
    id: signalSpy

    SignalSpy {}
  }
}
