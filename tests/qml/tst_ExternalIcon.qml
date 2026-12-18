import QtQuick
import QtTest
import Holonight.Core

import Holonight.Components

TestCase {
    id: root

    name: "ExternalIcon"

    Component {
        id: iconComponent
        ExternalIcon {}
    }

    function init() {
        failOnWarning(/.*Binding loop detected.*/)
    }

    function test_defaults() {
        const icon = createTemporaryObject(iconComponent, null)
        verify(icon)
        compare(icon.iconSize, 24)
        compare(icon.implicitWidth, 24)
        compare(icon.implicitHeight, 24)
        compare(icon.usesSemanticTint, false)
        compare(String(icon.resolvedExactSource), "")
    }

    function test_semantic_named_icon_uses_tinted_path_when_available() {
        const icon = createTemporaryObject(iconComponent, null, {
            iconName: "folder-symbolic"
        })
        verify(icon)
        compare(icon.usesSemanticTint, true)
        compare(String(icon.resolvedExactSource), "")
    }

    function test_asynchronous_option_with_installed_core() {
        const icon = createTemporaryObject(iconComponent, null, { iconName: "folder-symbolic", asynchronous: true })
        verify(icon)
        const semanticIcon = icon.children[0]
        verify(semanticIcon)
        if ("asynchronous" in semanticIcon) {
            compare(semanticIcon.asynchronous, true)
            icon.asynchronous = false
            compare(semanticIcon.asynchronous, false)
        }
    }

    function test_named_icon_uses_explicit_semantic_path() {
        const icon = createTemporaryObject(iconComponent, null, {
            iconName: "nonexistent-holonight-test-icon"
        })
        verify(icon)
        compare(icon.usesSemanticTint, true)
        compare(String(icon.resolvedExactSource), "")
    }

    function test_prefer_semantic_tint_false_keeps_named_icon_exact() {
        const icon = createTemporaryObject(iconComponent, null, {
            iconName: "folder-symbolic",
            fallbackIconName: "application-x-executable",
            preferSemanticTint: false
        })
        verify(icon)
        compare(icon.usesSemanticTint, false)
        verify(String(icon.resolvedExactSource).startsWith("image://icon/"))
    }

    function test_absolute_path_becomes_file_url() {
        const icon = createTemporaryObject(iconComponent, null, {
            iconName: "/tmp/example.svg"
        })
        verify(icon)
        compare(icon.usesSemanticTint, false)
        compare(String(icon.resolvedExactSource), "file:///tmp/example.svg")
    }

    function test_file_url_remains_file_url() {
        const icon = createTemporaryObject(iconComponent, null, {
            iconName: "file:///tmp/example.svg"
        })
        verify(icon)
        compare(icon.usesSemanticTint, false)
        compare(String(icon.resolvedExactSource), "file:///tmp/example.svg")
    }

    function test_resource_url_remains_resource_url() {
        const icon = createTemporaryObject(iconComponent, null, {
            iconName: "qrc:/HolonightShell/logo.png"
        })
        verify(icon)
        compare(icon.usesSemanticTint, false)
        compare(String(icon.resolvedExactSource), "qrc:/HolonightShell/logo.png")
    }

    function test_fallback_icon_used_when_empty() {
        const icon = createTemporaryObject(iconComponent, null, {
            fallbackIconName: "dialog-information",
            preferSemanticTint: false
        })
        verify(icon)
        compare(icon.usesSemanticTint, false)
        compare(String(icon.resolvedExactSource), "image://icon/dialog-information")
    }

    function test_missing_icon_data() {
        return [
            { tag: "exact-sync", name: "/nonexistent-holonight-primary.svg", asynchronous: false },
            { tag: "exact-async", name: "/nonexistent-holonight-primary.svg", asynchronous: true },
            { tag: "semantic-sync", name: "nonexistent-holonight-primary", asynchronous: false },
            { tag: "semantic-async", name: "nonexistent-holonight-primary", asynchronous: true }
        ]
    }

    function test_missing_icon(data) {
        const icon = createTemporaryObject(iconComponent, null, {
            iconName: data.name,
            fallbackIconName: "application-x-executable",
            asynchronous: data.asynchronous
        })
        tryCompare(icon, "effectiveIconName", "application-x-executable")
        compare(icon.usesSemanticTint, false)
        compare(String(icon.resolvedExactSource), "image://icon/application-x-executable")
    }

    function test_changed_input_discards_pending_failure() {
        const icon = createTemporaryObject(iconComponent, null, {
            iconName: "/nonexistent-holonight-primary.svg",
            fallbackIconName: "application-x-executable"
        })
        compare(icon.effectiveIconName, "/nonexistent-holonight-primary.svg")
        // Use artwork compiled into the test harness instead of a host theme icon.
        const replacement = "qrc:/HolonightShell/media/artwork-fallback.svg"
        icon.iconName = replacement
        wait(0)
        compare(icon.effectiveIconName, replacement)
        compare(String(icon.resolvedExactSource), replacement)
        compare(icon.usesSemanticTint, false)
    }

    function test_missing_fallback_stays_on_exact_renderer() {
        const icon = createTemporaryObject(iconComponent, null, {
            iconName: "/nonexistent-holonight-primary.svg",
            fallbackIconName: "/nonexistent-holonight-fallback.svg"
        })
        tryCompare(icon, "effectiveIconName", "/nonexistent-holonight-fallback.svg")
        compare(icon.usesSemanticTint, false)
        compare(String(icon.resolvedExactSource), "file:///nonexistent-holonight-fallback.svg")
    }

    function test_pixmap_url_used_without_named_icon() {
        const icon = createTemporaryObject(iconComponent, null, {
            pixmapUrl: "image://tray/example"
        })
        verify(icon)
        compare(icon.usesSemanticTint, false)
        compare(String(icon.resolvedExactSource), "image://tray/example")
    }
}
