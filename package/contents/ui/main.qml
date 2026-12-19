/*
 * SPDX-FileCopyrightText: 2025 Agundur <info@agundur.de>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 *
 */

import QtQuick
import QtQuick.Controls 6.5 as Controls
import QtQuick.Layouts
import de.agundur.kfritz 0.1
import org.kde.kirigami 2.20 as Kirigami
import org.kde.plasma.components as PlasmaComponents
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.plasmoid
import org.kde.prison as Prison

PlasmoidItem {
    // Trennlinie unter dem Header
    //  ListModel {
    //     id: dummyModel
    //     ListElement {
    //         name: "Granny"
    //         number: "+49 999 1234567"
    //         time: "12:30"
    //     }
    //     ListElement {
    //         name: "El jefe"
    //         number: "+1 555-0199"
    //         time: "11:05"
    //     }
    //     ListElement {
    //         name: "ACME limited"
    //         number: "+44 7700 900000"
    //         time: "09:50"
    //     }
    // }

    id: root

    property string host: Plasmoid.configuration.Host //"192.168.178.1"
    property int port: Plasmoid.configuration.Port //49000
    property string cfg_viewMode: "fullRepresentation"
    property bool callMonitorConnected: false
    property bool showCallerInfo: false
    property bool testMode: false
    property bool pendingClearsContactName: false
    readonly property bool hasBackground: (Plasmoid.effectiveBackgroundHints & PlasmaCore.Types.DefaultBackground) !== 0

    toolTipMainText: Plasmoid.title
    preferredRepresentation: {
        if (Plasmoid.location === PlasmaCore.Types.Floating || Plasmoid.location === PlasmaCore.Types.Desktop)
            return cfg_viewMode === "Compact" ? compactRepresentation : fullRepresentation;

        return compactRepresentation;
    }
    Plasmoid.icon: "call-incoming"
    Plasmoid.status: PlasmaCore.Types.ActiveStatus
    Plasmoid.backgroundHints: PlasmaCore.Types.DefaultBackground | PlasmaCore.Types.ConfigurableBackground
    Layout.fillWidth: true
    Layout.fillHeight: true
    width: 400
    height: 300
    function checkMissedCalls() {
        // Fire-and-forget — checkMissedCalls() now runs the SOAP call on a
        // background thread and reports back via missedCallsChecked()
        // (Connections below) instead of a direct return value, so this
        // can no longer freeze the panel.
        plugin.checkMissedCalls(Plasmoid.configuration.LastSeenCallId);
    }

    function refreshAllPhonebooks() {
        // Re-downloads every phonebook the box has (overwrites the local
        // cache), then reloads the in-memory lookup tables for the
        // currently assigned Contacts/Blocklist roles from those fresh
        // files — a stale cache silently fails to recognize numbers a
        // WebDAV-synced blocklist has picked up since the last manual
        // "Get Phonebook" click.
        plugin.getPhonebookList(Plasmoid.configuration.Host, Plasmoid.configuration.Port, Plasmoid.configuration.Login, Plasmoid.configuration.Password);
        plugin.setContactsPhonebooks(Plasmoid.configuration.ContactsPhonebooks, Plasmoid.configuration.CountryCode);
        plugin.setBlocklistPhonebooks(Plasmoid.configuration.BlocklistPhonebooks, Plasmoid.configuration.CountryCode);
    }

    // Bind to the configuration values so changes in Plasma's property map
    // reliably reach the backend. Coalesce changes made in one settings apply.
    readonly property var statusBarConfiguration: ({
        enabled: Plasmoid.configuration.StatusBarEnabled,
        host: Plasmoid.configuration.Host,
        port: Plasmoid.configuration.Port,
        user: Plasmoid.configuration.Login,
        password: Plasmoid.configuration.Password
    })

    onStatusBarConfigurationChanged: Qt.callLater(root.configureStatusBar)

    function configureStatusBar() {
        const config = statusBarConfiguration;
        desktopStatus.configure(config.enabled, config.host, config.port, config.user, config.password);
    }

    readonly property string internetStatusText: desktopStatus.internetState === 1 ? i18n("Internet online") : desktopStatus.internetState === 0 ? i18n("Internet offline") : i18n("Internet status unknown")
    readonly property string guestStatusText: desktopStatus.guestState === 1 ? i18n("Guest Wi-Fi on") : desktopStatus.guestState === 0 ? i18n("Guest Wi-Fi off") : i18n("Guest Wi-Fi unknown")
    readonly property string guestToggleText: desktopStatus.guestState === 1 ? i18n("Turn guest Wi-Fi off") : i18n("Turn guest Wi-Fi on")
    readonly property bool guestCanToggle: Plasmoid.configuration.StatusBarEnabled && desktopStatus.guestState >= 0 && !desktopStatus.busy
    readonly property bool guestCanShowQr: guestCanToggle && desktopStatus.guestState === 1

    function formatRate(bitsPerSecond) {
        return i18n("%1 Mbit/s", (Number(bitsPerSecond) / 1000000).toLocaleString(Qt.locale(), 'f', 2));
    }

    readonly property string internetTooltip: {
        const d = desktopStatus.internetDetails;
        let lines = [root.internetStatusText];
        if (d.accessType === undefined && Object.keys(d).length === 0) {
            lines.push(desktopStatus.internetDetailsBusy ? i18n("Loading connection details…") : i18n("Connection details unavailable"));
            return lines.join("\n");
        }
        if (d.accessType !== undefined) {
            let type = d.accessType.replace("X_AVM-DE_", "");
            if (type === "Cable") type = i18n("Cable");
            if (type === "Fiber") type = i18n("Fiber");
            lines.push(i18n("Connection type: %1", type));
        }
        if (d.linkStatus !== undefined)
            lines.push(i18n("Physical link: %1", d.linkStatus === "Up" ? i18n("Up") : d.linkStatus === "Down" ? i18n("Down") : d.linkStatus));
        if (d.receiveRate !== undefined && d.sendRate !== undefined)
            lines.push(i18n("Current download/upload: %1 / %2", root.formatRate(Number(d.receiveRate) * 8), root.formatRate(Number(d.sendRate) * 8)));
        if (d.maxDown !== undefined && d.maxUp !== undefined)
            lines.push(i18n("Maximum download/upload: %1 / %2", root.formatRate(d.maxDown), root.formatRate(d.maxUp)));
        if (d.uptime !== undefined) {
            const seconds = Number(d.uptime);
            lines.push(i18n("Connection duration: %1 h %2 min", Math.floor(seconds / 3600), Math.floor(seconds % 3600 / 60)));
        }
        if (d.ipv4 !== undefined) lines.push(i18n("WAN IPv4: %1", d.ipv4));
        if (d.ipv6 !== undefined) lines.push(i18n("WAN IPv6: %1", d.ipv6));
        if (d.dslProfile !== undefined) lines.push(i18n("DSL profile: %1", d.dslProfile));
        if (d.crcErrors !== undefined) lines.push(i18n("DSL CRC errors: %1", d.crcErrors));
        if (d.mobileTechnology !== undefined) lines.push(i18n("Mobile network: %1", d.mobileTechnology));
        if (d.mobileSignal !== undefined) lines.push(i18n("Mobile signal: %1 dBm", d.mobileSignal));
        return lines.join("\n");
    }

    StatusBar {
        id: desktopStatus
        onQrContentChanged: {
            if (qrContent !== "") {
                guestQrDialog.show();
                guestQrDialog.raise();
                guestQrDialog.requestActivate();
            } else if (guestQrDialog.visible) {
                guestQrDialog.close();
            }
        }
        onOperationFailedChanged: {
            if (operationFailed) {
                guestErrorDialog.show();
                guestErrorDialog.raise();
                guestErrorDialog.requestActivate();
            } else if (guestErrorDialog.visible) {
                guestErrorDialog.close();
            }
        }
    }

    Plasmoid.contextualActions: [
        PlasmaCore.Action {
            text: root.guestToggleText
            icon.name: desktopStatus.guestState === 1 ? "network-wireless-offline" : "network-wireless"
            visible: Plasmoid.configuration.StatusBarEnabled
            enabled: root.guestCanToggle
            onTriggered: desktopStatus.setGuestEnabled(desktopStatus.guestState === 0)
        },
        PlasmaCore.Action {
            text: i18n("QR code")
            icon.name: "view-barcode-qr"
            visible: Plasmoid.configuration.StatusBarEnabled
            enabled: root.guestCanShowQr
            onTriggered: desktopStatus.requestQr()
        }
    ]

    Window {
        id: guestQrDialog
        title: i18n("Guest Wi-Fi")
        flags: Qt.Dialog
        transientParent: null
        color: Kirigami.Theme.backgroundColor
        width: Math.max(280, qrHeading.implicitWidth + 32)
        height: minimumHeight
        minimumWidth: 280
        minimumHeight: 216 + qrHeading.implicitHeight + qrCloseButton.implicitHeight
                       + 2 * qrDialogLayout.spacing + 32
        visible: false
        onClosing: desktopStatus.clearQr()

        ColumnLayout {
            id: qrDialogLayout
            anchors.fill: parent
            anchors.margins: 16
            spacing: Kirigami.Units.largeSpacing
            Controls.Label {
                id: qrHeading
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: i18n("Scan to join guest Wi-Fi")
            }
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 216
                Layout.minimumHeight: 216

                Prison.Barcode {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height)
                    height: width
                    barcodeType: Prison.Barcode.QRCode
                    content: desktopStatus.qrContent
                    foregroundColor: "black"
                    backgroundColor: "white"
                }
            }
            Controls.Button {
                id: qrCloseButton
                Layout.alignment: Qt.AlignHCenter
                text: i18n("Close")
                onClicked: guestQrDialog.close()
            }
        }
    }

    Window {
        id: guestErrorDialog
        title: i18n("Guest Wi-Fi")
        flags: Qt.Dialog
        transientParent: null
        color: Kirigami.Theme.backgroundColor
        width: 360
        height: errorDialogLayout.implicitHeight + 32
        visible: false

        ColumnLayout {
            id: errorDialogLayout
            anchors.centerIn: parent
            width: parent.width - 32
            spacing: Kirigami.Units.largeSpacing
            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Guest Wi-Fi request failed")
                wrapMode: Text.WordWrap
            }
            Controls.Label {
                Layout.fillWidth: true
                text: i18n("Check the FRITZ!Box connection and access permissions.")
                wrapMode: Text.WordWrap
            }
            Controls.Button {
                Layout.alignment: Qt.AlignRight
                text: i18n("Close")
                onClicked: guestErrorDialog.close()
            }
        }
    }

    Component.onCompleted: {
        configureStatusBar();
        plugin.setHost(Plasmoid.configuration.Host);
        plugin.setCredentials(Plasmoid.configuration.Host, Plasmoid.configuration.Port, Plasmoid.configuration.Login, Plasmoid.configuration.Password);
        plugin.connectToFritzBox();
        plugin.setContactsPhonebooks(Plasmoid.configuration.ContactsPhonebooks, Plasmoid.configuration.CountryCode);
        plugin.setBlocklistPhonebooks(Plasmoid.configuration.BlocklistPhonebooks, Plasmoid.configuration.CountryCode);
        startupMissedCallsTimer.start();
        if (Plasmoid.configuration.AutoSyncPhonebooks)
            autoSyncStartupTimer.start();
    }

    onExpandedChanged: if (expanded)
        plugin.clearMissedBadge()

    Timer {
        // checkMissedCalls() blocks on a SOAP call — give the network a
        // moment at login/plasmashell start instead of hitting it from
        // Component.onCompleted, matching FritzCallMonitor's own 5s delay.
        id: startupMissedCallsTimer
        interval: 5000
        onTriggered: checkMissedCalls()
    }

    Timer {
        // Offset from startupMissedCallsTimer so the two blocking network
        // sequences don't overlap on login.
        id: autoSyncStartupTimer
        interval: 10000
        onTriggered: refreshAllPhonebooks()
    }

    Timer {
        id: autoSyncRecurringTimer
        interval: Plasmoid.configuration.AutoSyncIntervalDays * 24 * 60 * 60 * 1000
        running: Plasmoid.configuration.AutoSyncPhonebooks
        repeat: true
        onTriggered: refreshAllPhonebooks()
    }

    property string mobileOsdId: ""
    MobileCallReceiver {
        id: mobileReceiver
        enabled: Plasmoid.configuration.MobileEnabled
        port: Plasmoid.configuration.MobilePort
        pairingKey: Plasmoid.configuration.MobileKey
        onIncomingCall: (id, name, number, label) => plugin.handleMobileCall(id, name, number, label)
        onCallerUpdated: (id, name, number, label) => plugin.updateMobileCall(id, name, number, label)
        onCallerIdentified: (id, name, number, label) => plugin.showMobileCallerId(id, name, number, label)
        onTestMessage: label => plugin.showMobileTest(label)
        onCallEnded: id => { if (root.mobileOsdId === id) { callOsd.hide(); root.mobileOsdId = ""; } }
    }

    CallOsd {
        id: callOsd
    }

    Connections {
        target: Plasmoid.configuration
        function onOsdEnabledChanged() {
            if (!Plasmoid.configuration.OsdEnabled)
                callOsd.hide();
        }
    }

    Connections {
        target: plugin
        function onMobileCallSuppressed(id) { if (root.mobileOsdId === id) { callOsd.hide(); root.mobileOsdId = ""; } }
        function onMobileIncomingCall(id, name, number) {
            root.mobileOsdId = id;
            if (Plasmoid.configuration.OsdEnabled)
                callOsd.showCall(name, number, Plasmoid.configuration.OsdFont, Plasmoid.configuration.OsdPosition, Plasmoid.configuration.OsdTextColor);
        }
        function onMobileCallerUpdated(id, name, number) {
            if (root.mobileOsdId === id && Plasmoid.configuration.OsdEnabled)
                callOsd.showCall(name, number, Plasmoid.configuration.OsdFont, Plasmoid.configuration.OsdPosition, Plasmoid.configuration.OsdTextColor);
        }
        function onIncomingCall(name, number) {
            root.mobileOsdId = "";
            if (Plasmoid.configuration.OsdEnabled)
                callOsd.showCall(name, number, Plasmoid.configuration.OsdFont,
                                 Plasmoid.configuration.OsdPosition, Plasmoid.configuration.OsdTextColor);
        }
    }

    KFritzCorePlugin {
        id: plugin
    }

    Kirigami.PromptDialog {
        id: clearHistoryPrompt

        title: i18n("Clear call history?")
        subtitle: i18n("This only clears the list shown here — it does not delete anything on the FritzBox itself.")
        standardButtons: Kirigami.Dialog.Cancel

        customFooterActions: [
            Kirigami.Action {
                text: i18n("Clear")
                icon.name: "edit-clear-history"
                onTriggered: {
                    plugin.clearRecentCalls();
                    clearHistoryPrompt.close();
                }
            }
        ]
    }

    Connections {
        function onCurrentCallerChanged() {
            showCallerInfo = true;
            hideTimer.restart();
        }

        function onMissedCallsChecked(newLastSeenId) {
            Plasmoid.configuration.LastSeenCallId = newLastSeenId;
        }

        function onAddPhonebookEntryFinished(ok) {
            addEntryError.visible = !ok;
            if (ok && pendingClearsContactName) {
                newContactName.text = "";
            }
        }

        target: plugin
    }

    Timer {
        id: hideTimer

        interval: 10000 // 10 Sekunden
        running: false
        repeat: false
        onTriggered: showCallerInfo = false
    }

    fullRepresentation: Kirigami.ScrollablePage {
        id: fullPage

        background: null
        padding: 0
        Kirigami.Theme.inherit: true
        // Optionaler Seitentitel (erscheint z.B. in der mobilen Toolbar)
        title: i18n("Recent Calls")

        ListView {
            id: callsList

            clip: true
            model: plugin.recentCallsModel

            // flacher Delegate ohne Hintergrund
            delegate: Controls.ItemDelegate {
                required property string name
                required property string number
                required property string callSource
                required property string time
                required property bool blocked

                // Kein Hintergrund zeichnen:
                background: null
                hoverEnabled: true
                padding: Kirigami.Units.smallSpacing

                Kirigami.Separator {
                    visible: hasBackground
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                }

                contentItem: RowLayout {
                    spacing: Kirigami.Units.smallSpacing

                    // Blocked is also conveyed via icon + strikethrough, not
                    // color alone.
                    Kirigami.Icon {
                        source: blocked ? "call-stop" : "user"
                        // isMask: true is required for `color` to actually
                        // take effect — without it Kirigami.Icon silently
                        // ignores the color property on non-auto-detected
                        // icons and just renders them in their own colors.
                        isMask: true
                        color: blocked ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
                        Layout.alignment: Qt.AlignVCenter
                    }

                    // Two-line title/subtitle instead of one RichText line
                    // built from string concatenation — avoids caller-name
                    // data being interpreted as HTML, and reads more clearly
                    // than everything crammed onto one line.
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        Controls.Label {
                            // Falls back to the number when there's no
                            // resolved name, so the title line is never
                            // empty.
                            text: blocked ? number : (name.length > 0 ? name : number)
                            textFormat: Text.PlainText
                            font.bold: true
                            font.strikeout: blocked
                            color: blocked ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.textColor
                            wrapMode: Text.NoWrap
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                        Controls.Label {
                            visible: !blocked
                            text: [number, callSource, time].filter(value => value.length > 0).join(" – ")
                            textFormat: Text.PlainText
                            // See the header-label fallback below — same
                            // undefined-color bug on a plain Controls.Label.
                            color: Kirigami.Theme.subtitleColor ?? "#666666"
                            wrapMode: Text.NoWrap
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }

                    }

                }

            }

            Kirigami.PlaceholderMessage {
                anchors.centerIn: parent
                width: parent.width - Kirigami.Units.gridUnit * 4
                // Model exists as soon as the plugin is instantiated, so an
                // empty list here genuinely means "no calls yet" rather than
                // "still loading" — there's no separate loading state to
                // race against.
                visible: callsList.count === 0
                icon.name: "call-start"
                text: i18n("No calls yet")
            }

        }

        footer: ColumnLayout {
            visible: Plasmoid.configuration.StatusBarEnabled
            height: visible ? implicitHeight : 0
            spacing: 0

            Kirigami.Separator { Layout.fillWidth: true }

            RowLayout {
                Layout.fillWidth: true
                Layout.margins: Kirigami.Units.smallSpacing
                spacing: Kirigami.Units.smallSpacing

                Rectangle {
                    Layout.preferredWidth: 10
                    Layout.preferredHeight: 10
                    radius: 5
                    color: desktopStatus.internetState === 1 ? Kirigami.Theme.positiveTextColor : desktopStatus.internetState === 0 ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.disabledTextColor
                }
                Controls.Label {
                    text: root.internetStatusText
                    font: Kirigami.Theme.smallFont
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    Controls.ToolTip {
                        id: internetTip
                        text: root.internetTooltip
                        visible: internetHover.hovered
                        timeout: -1
                        onVisibleChanged: desktopStatus.setInternetDetailsVisible(visible)
                        contentItem: Controls.Label {
                            text: internetTip.text
                            textFormat: Text.PlainText
                        }
                    }
                    HoverHandler { id: internetHover }
                }
                Controls.ToolButton {
                    text: root.guestStatusText
                    font: Kirigami.Theme.smallFont
                    icon.name: desktopStatus.guestState === 1 ? "network-wireless" : "network-wireless-offline"
                    enabled: root.guestCanToggle
                    onClicked: desktopStatus.setGuestEnabled(desktopStatus.guestState === 0)
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.text: root.guestToggleText
                }
                Controls.ToolButton {
                    text: i18n("QR code")
                    icon.name: "view-barcode-qr"
                    display: Controls.AbstractButton.IconOnly
                    enabled: root.guestCanShowQr
                    onClicked: desktopStatus.requestQr()
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.text: text
                }
            }
        }

        // Header-Bereich oben: Überschrift + Statuszeile (aus Kirigami Gallery übernommenes Muster)
        header: ColumnLayout {
            Kirigami.Heading {
                level: 2
                text: i18n("Recent Calls") // Überschrift der Seite
                Layout.alignment: Qt.AlignHCenter // zentriert
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing

                Controls.Label {
                    text: "FRITZ!Box"
                    horizontalAlignment: Text.AlignLeft
                    font.pointSize: 10
                    // Verified via plasmoidviewer: Kirigami.Theme.subtitleColor
                    // resolves to undefined on a plain Controls.Label here,
                    // and Qt silently defaults an undefined color assignment
                    // to black — invisible against a dark panel. The
                    // fallback isn't dead defensive code, it's load-bearing.
                    color: Kirigami.Theme.subtitleColor ?? "#666666"
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Kirigami.Units.smallSpacing

                    // Color alone isn't accessible (colorblind users can't
                    // tell red from green) — icon shape + tooltip text carry
                    // the same information redundantly.
                    Kirigami.Icon {
                        // implicitWidth/Height are only a Layout sizing
                        // hint — the icon's actual rendered pixmap ignored
                        // them and rendered oversized/clipped instead of
                        // scaled. width/height controls the real render size.
                        width: Kirigami.Units.gridUnit * 0.8
                        height: Kirigami.Units.gridUnit * 0.8
                        source: plugin.callMonitorConnected ? "network-connect-symbolic" : "network-disconnect-symbolic"
                        // isMask: true is required for `color` to actually
                        // take effect — confirmed via qmlplugindump
                        // (Kirigami.Icon has both isMask and color
                        // properties; color is silently ignored without it).
                        // The plain -symbolic icon alone rendered its own
                        // tiny, low-contrast default color, which is what
                        // looked like "black on black" during testing.
                        isMask: true
                        color: plugin.callMonitorConnected ? Kirigami.Theme.positiveTextColor : Kirigami.Theme.negativeTextColor
                        Layout.alignment: Qt.AlignVCenter

                        Controls.ToolTip.visible: statusIconHover.hovered
                        Controls.ToolTip.text: plugin.callMonitorConnected ? i18n("Call Monitor connected") : i18n("Call Monitor disconnected")

                        HoverHandler {
                            id: statusIconHover
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                    }

                    Controls.ToolButton {
                        icon.name: "view-refresh"
                        text: i18n("Check for missed calls")
                        display: Controls.ToolButton.IconOnly
                        Layout.alignment: Qt.AlignVCenter
                        onClicked: checkMissedCalls()

                        Controls.ToolTip.visible: hovered
                        Controls.ToolTip.text: text
                    }

                    Controls.ToolButton {
                        // Only clutters the toolbar when there's actually
                        // something to clear.
                        visible: callsList.count > 0
                        icon.name: "edit-clear-history"
                        text: i18n("Clear call history")
                        display: Controls.ToolButton.IconOnly
                        Layout.alignment: Qt.AlignVCenter
                        onClicked: clearHistoryPrompt.open()

                        Controls.ToolTip.visible: hovered
                        Controls.ToolTip.text: text
                    }

                    HelpTipButton {
                        helpText: i18n("Dial: #96*5* to enable the CallMonitor on your Fritz!Box")
                        Layout.alignment: Qt.AlignVCenter
                    }

                }

            }

            ColumnLayout {
                Layout.fillWidth: true
                visible: showCallerInfo && plugin.callerUnknown

                Controls.Label {
                    text: i18n("Unknown number: %1", plugin.currentCallerNumber)
                }

                RowLayout {
                    Layout.fillWidth: true

                    Controls.TextField {
                        id: newContactName

                        placeholderText: i18n("Name")
                        Layout.fillWidth: true
                    }

                    Controls.ComboBox {
                        id: newContactType

                        property var typeValues: ["home", "mobile", "work"]

                        model: [i18n("Private"), i18n("Mobile"), i18n("Business")]
                    }

                    Controls.Button {
                        text: i18n("Add to Contacts")
                        enabled: Plasmoid.configuration.ContactsWriteTarget !== -1 && newContactName.text.length > 0
                        onClicked: {
                            // addPhonebookEntry() runs on a background thread
                            // now — result arrives later via
                            // addPhonebookEntryFinished (Connections below).
                            // Remember that this click was the one clearing
                            // the name field on success (Add-to-Blocklist
                            // doesn't touch it).
                            pendingClearsContactName = true;
                            plugin.addPhonebookEntry(Plasmoid.configuration.ContactsWriteTarget, newContactName.text, plugin.currentCallerNumber, newContactType.typeValues[newContactType.currentIndex]);
                        }
                    }

                    Controls.Button {
                        text: i18n("Add to Blocklist")
                        enabled: Plasmoid.configuration.BlocklistWriteTarget !== -1
                        onClicked: {
                            pendingClearsContactName = false;
                            plugin.addPhonebookEntry(Plasmoid.configuration.BlocklistWriteTarget, i18n("Blocked"), plugin.currentCallerNumber, "home");
                        }
                    }

                }

                Kirigami.InlineMessage {
                    id: addEntryError
                    Layout.fillWidth: true
                    visible: false
                    type: Kirigami.MessageType.Error
                    text: i18n("Could not reach the FritzBox — entry was not added. Check your connection and try again.")
                    showCloseButton: true
                }

            }

            Kirigami.Separator {
            }

        }

    }

    compactRepresentation: Item {
        id: compactView

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            onClicked: {
                expanded = !expanded;
            }
            cursorShape: Qt.PointingHandCursor
        }

        Kirigami.Icon {
            id: iconItem

            source: "call-incoming"
            anchors.fill: parent
        }

        Rectangle {
            visible: plugin.missedCount > 0
            width: Math.max(badgeLabel.implicitWidth + Kirigami.Units.smallSpacing, Kirigami.Units.gridUnit)
            height: Kirigami.Units.gridUnit
            radius: height / 2
            color: Kirigami.Theme.negativeBackgroundColor
            anchors.top: parent.top
            anchors.right: parent.right

            Controls.Label {
                id: badgeLabel

                anchors.centerIn: parent
                text: plugin.missedCount > 99 ? "99+" : plugin.missedCount
                // highlightedTextColor rather than negativeTextColor: the
                // latter is a signal color for text-on-normal-background,
                // not guaranteed to contrast against negativeBackgroundColor
                // itself.
                color: Kirigami.Theme.highlightedTextColor
                font.pixelSize: Kirigami.Units.gridUnit * 0.6
            }

        }

    }

}
