import QtQuick
import QtQuick.Layouts
import Holonight.Core
import HolonightShell

ColumnLayout {
    id: root
    objectName: "powerProfilesSection"
    visible: PowerProfilesService.available
    spacing: 4

    HnLabel {
        rawText: qsTr("Power profile")
        role: HnTypographyRole.Caption
        color: HoloniightPalette.textPrimary
        font.weight: Font.Medium
        opacity: 0.7
        Layout.fillWidth: true
    }

    RowLayout {
        Layout.fillWidth: false
        Layout.alignment: Qt.AlignHCenter
        Layout.topMargin: 8
        Layout.bottomMargin: 8
        spacing: 22

        ProfileButton {
            id: saverButton
            objectName: "saverProfileButton"
            profileName: "power-saver"
            iconName: "power-profile-power-saver-symbolic"
            caption: qsTr("Power Saver")
            isActive: PowerProfilesService.activeProfile === "power-saver"
            isEnabled: PowerProfilesService.hasPowerSaver
            onActivated: profile => PowerProfilesService.setProfile(profile)
        }

        ProfileButton {
            id: balancedButton
            objectName: "balancedProfileButton"
            profileName: "balanced"
            iconName: "power-profile-balanced-symbolic"
            caption: qsTr("Balanced")
            isActive: PowerProfilesService.activeProfile === "balanced"
            isEnabled: PowerProfilesService.hasBalanced
            onActivated: profile => PowerProfilesService.setProfile(profile)
        }

        ProfileButton {
            id: performanceButton
            objectName: "performanceProfileButton"
            profileName: "performance"
            iconName: "power-profile-performance-symbolic"
            caption: qsTr("Performance")
            isActive: PowerProfilesService.activeProfile === "performance"
            isEnabled: PowerProfilesService.hasPerformance
            onActivated: profile => PowerProfilesService.setProfile(profile)
        }

    }

    HnLabel {
        objectName: "profileCaption"
        Layout.alignment: Qt.AlignHCenter
        rawText: {
            const buttons = [saverButton, balancedButton, performanceButton];
            const button = buttons.find(b => b.hovered) ?? buttons.find(b => b.visualFocus)
                ?? buttons.find(b => b.isActive);
            return button ? button.caption : " ";
        }
        role: HnTypographyRole.Caption
        color: HoloniightPalette.accentCyan
        font.weight: Font.Medium
    }
}
