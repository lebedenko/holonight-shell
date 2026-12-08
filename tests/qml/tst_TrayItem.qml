import QtQuick
import QtTest
import Holonight.Core

import HolonightShell

TestCase {
    id: root

    name: "TrayItem"
    when: windowShown
    visible: true
    width: 480
    height: 80

    Component {
        id: traySectionComponent

        TraySection {
            width: implicitWidth
            barMonitorName: "DP-1"
        }
    }

    function cleanup() {
        TopbarTestSeed.clearTray()
    }

    function traySection() {
        const section = createTemporaryObject(traySectionComponent, root)
        verify(section)
        return section
    }

    function trayItem(section, key) {
        return findChild(section, "trayItem-" + key)
    }

    function glow(section, key) {
        const item = root.trayItem(section, key)
        verify(item)
        verify(item.showShellBadge)
        const pulse = findChild(item, "trayBadgePulse")
        verify(pulse)
        return pulse
    }

    function verifySteady(pulse) {
        compare(pulse.running, false)
        compare(pulse.value, 0.25)
    }

    function test_initial_and_new_monitor_badges_are_steady() {
        TopbarTestSeed.setTrayItem("urgent", "NeedsAttention")
        const section = root.traySection()
        TopbarTestSeed.setTrayItem("unread", "Active", true)
        wait(0)
        verifySteady(glow(section, "urgent"))
        verifySteady(glow(section, "unread"))
        const addedMonitor = root.traySection()
        verifySteady(glow(addedMonitor, "urgent"))
        verifySteady(glow(addedMonitor, "unread"))
    }

    function test_promotion_pulses_once_and_overlapping_sources_hold_steady() {
        const section = root.traySection()
        for (let i = 0; i <= section.maxVisible; ++i)
            TopbarTestSeed.setTrayItem("item" + i, "Active")
        const key = "item" + section.maxVisible
        compare(root.trayItem(section, key), null)

        TopbarTestSeed.setTrayItem(key, "NeedsAttention")
        tryVerify(() => root.glow(section, key).value > 0.25)
        compare(root.trayItem(section, key).index, 0)
        const pulse = root.glow(section, key)
        tryCompare(pulse, "running", false, 2500)
        verifySteady(pulse)

        TopbarTestSeed.setTrayItem(key, "NeedsAttention", true)
        TopbarTestSeed.setTrayItem(key, "Active", true)
        wait(0)
        verifySteady(root.glow(section, key))
    }

    function test_clear_or_hide_stops_the_pulse_data() {
        return [{tag: "clear", hide: false}, {tag: "hide", hide: true}]
    }

    function test_clear_or_hide_stops_the_pulse(data) {
        TopbarTestSeed.setTrayItem("item", "Active")
        const section = root.traySection()
        TopbarTestSeed.setTrayItem("item", "Active", true)
        const pulse = root.glow(section, "item")
        tryVerify(() => pulse.value > 0.25)
        if (data.hide)
            section.visible = false
        else
            TopbarTestSeed.setTrayItem("item", "Active")
        verifySteady(pulse)
        section.visible = true
        wait(0)
        verifySteady(pulse)
    }

    function test_reopening_overflow_does_not_replay_cue() {
        const section = root.traySection()
        for (let i = 0; i <= section.maxVisible; ++i)
            TopbarTestSeed.setTrayItem("urgent" + i, i < section.maxVisible ? "NeedsAttention" : "Active")
        const key = "urgent" + section.maxVisible
        section.expanded = true
        TopbarTestSeed.setTrayItem(key, "NeedsAttention")
        tryVerify(() => root.glow(section, key).value > 0.25)
        section.expanded = false
        compare(root.trayItem(section, key), null)
        section.expanded = true
        wait(0)
        verifySteady(root.glow(section, key))
    }

    function test_hidden_attention_stays_steady_when_overflow_opens() {
        const section = root.traySection()
        for (let i = 0; i <= section.maxVisible; ++i)
            TopbarTestSeed.setTrayItem("item" + i, i < section.maxVisible ? "NeedsAttention" : "Active")
        const key = "item" + section.maxVisible
        TopbarTestSeed.setTrayItem(key, "NeedsAttention")
        wait(0)
        compare(root.trayItem(section, key), null)
        section.expanded = true
        wait(0)
        verifySteady(root.glow(section, key))
    }

    Component {
        id: trayItemComponent

        TrayItem {
            index: 0
            size: 36
            barMonitorName: "DP-1"
            service: "org.example.Tray"
            objectPath: "/StatusNotifierItem"
            iconName: ""
            attentionIconName: ""
            iconPixmapUrl: ""
            attentionPixmapUrl: ""
            status: "Active"
            title: "Tray"
            itemKey: "org.example.Tray:/StatusNotifierItem"
            tooltipTitle: ""
            tooltipDescription: ""
            tooltipIconName: ""
            hasUnread: false
        }
    }

    function externalIcon(item) {
        const icon = findChild(item, "externalIcon")
        verify(icon)
        return icon
    }

    function test_semantic_named_icon_uses_tinted_renderer_when_available() {
        const item = createTemporaryObject(trayItemComponent, null, {
            "iconName": "folder-symbolic"
        })
        verify(item)
        compare(root.externalIcon(item).usesSemanticTint, true)
    }

    function test_normal_named_app_icon_uses_semantic_renderer_without_forced_tint() {
        const item = createTemporaryObject(trayItemComponent, null, {
            "iconName": "rog-control-center"
        })
        verify(item)
        const icon = root.externalIcon(item)
        compare(icon.usesSemanticTint, true)
        compare(String(icon.resolvedExactSource), "")
    }

    function test_versioned_local_icon_uses_plain_image_loader() {
        const source = String(Qt.resolvedUrl("../../assets/logo.png"))
        const item = createTemporaryObject(trayItemComponent, root, { "iconName": source + "?v=1" })
        verify(item)
        const icon = root.externalIcon(item)
        const image = icon.children.find(child => child.fillMode !== undefined)
        verify(image)
        compare(icon.usesSemanticTint, false)
        tryCompare(image, "status", Image.Ready)
        compare(image.fillMode, Image.PreserveAspectFit)
        item.iconName = source + "?v=2"
        compare(String(image.source), source + "?v=2")
        tryCompare(image, "status", Image.Ready)
    }

    function test_pixmap_url_stays_on_plain_provider() {
        const item = createTemporaryObject(trayItemComponent, null, {
            "iconPixmapUrl": "image://tray/org.example.Tray:/StatusNotifierItem?v=1"
        })
        verify(item)
        const icon = root.externalIcon(item)
        compare(icon.usesSemanticTint, false)
        compare(String(icon.resolvedExactSource), "image://tray/org.example.Tray:/StatusNotifierItem?v=1")
    }
}
