// SPDX-FileCopyrightText: 2026 shlomalone
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick
import QtQuick.Layouts

// The panel drawn as a keyboard (arrangement=keyboard): a TKL, US ANSI. While
// modifiers are held, each key shows what it does with exactly those held, in
// full, never cut off. The focused app's shortcuts and the desktop's have
// their own colours; a key bound by both shows both, the desktop one marked,
// because the desktop usually takes the key first.
//
// Display only, like the list panel: nothing here takes input.
Rectangle {
    id: board

    property Theme theme
    // "CTRL+SHIFT": what is held, as the controller writes it.
    property string heldText: ""
    // keyboardKeys() from the controller: key -> {app: [...], global: [...]}.
    property var keys: ({})
    property string appName: ""
    property string message: ""
    property int maxWidth: 1400

    readonly property var held: heldText === "" ? [] : heldText.split("+")
    readonly property int pad: theme.paddingPanel
    readonly property int gap: Math.max(3, Math.round(theme.fontSizeBody * 0.35))
    // 15 units of main block, half a unit of air, 3 of navigation cluster.
    readonly property real units: 18.5
    readonly property real unit: (width - 2 * pad + gap) / units
    readonly property color appColor: theme.accent
    readonly property color globalColor: theme.brand

    // Each row: [key id as bindpeek names it, legend, width in units]. A null
    // id is air. Modifier keys use the canonical modifier names as ids.
    readonly property var rows: [
        [["Esc", "Esc", 1], [null, "", 1], ["F1", "F1", 1], ["F2", "F2", 1], ["F3", "F3", 1], ["F4", "F4", 1], [null, "", 0.5], ["F5", "F5", 1], ["F6", "F6", 1], ["F7", "F7", 1], ["F8", "F8", 1], [null, "", 0.5], ["F9", "F9", 1], ["F10", "F10", 1], ["F11", "F11", 1], ["F12", "F12", 1], [null, "", 0.5], ["Print", "PrtSc", 1], ["ScrollLock", "ScrLk", 1], ["Pause", "Pause", 1]],
        [["`", "`", 1], ["1", "1", 1], ["2", "2", 1], ["3", "3", 1], ["4", "4", 1], ["5", "5", 1], ["6", "6", 1], ["7", "7", 1], ["8", "8", 1], ["9", "9", 1], ["0", "0", 1], ["-", "-", 1], ["=", "=", 1], ["⌫", "Backspace", 2], [null, "", 0.5], ["Ins", "Ins", 1], ["Home", "Home", 1], ["PgUp", "PgUp", 1]],
        [["⇥", "Tab", 1.5], ["Q", "Q", 1], ["W", "W", 1], ["E", "E", 1], ["R", "R", 1], ["T", "T", 1], ["Y", "Y", 1], ["U", "U", 1], ["I", "I", 1], ["O", "O", 1], ["P", "P", 1], ["[", "[", 1], ["]", "]", 1], ["\\", "\\", 1.5], [null, "", 0.5], ["Del", "Del", 1], ["End", "End", 1], ["PgDown", "PgDn", 1]],
        [["CapsLock", "Caps", 1.75], ["A", "A", 1], ["S", "S", 1], ["D", "D", 1], ["F", "F", 1], ["G", "G", 1], ["H", "H", 1], ["J", "J", 1], ["K", "K", 1], ["L", "L", 1], [";", ";", 1], ["'", "'", 1], ["↵", "Enter", 2.25], [null, "", 3.5]],
        [["SHIFT", "Shift", 2.25], ["Z", "Z", 1], ["X", "X", 1], ["C", "C", 1], ["V", "V", 1], ["B", "B", 1], ["N", "N", 1], ["M", "M", 1], [",", ",", 1], [".", ".", 1], ["/", "/", 1], ["SHIFT", "Shift", 2.75], [null, "", 1.5], ["↑", "↑", 1], [null, "", 1]],
        [["CTRL", "Ctrl", 1.25], ["SUPER", "Super", 1.25], ["ALT", "Alt", 1.25], ["␣", "Space", 6.25], ["ALT", "Alt", 1.25], ["SUPER", "Super", 1.25], ["Menu", "Menu", 1.25], ["CTRL", "Ctrl", 1.25], [null, "", 0.5], ["←", "←", 1], ["↓", "↓", 1], ["→", "→", 1]]
    ]

    // Keys with shortcuts that no row draws (Volume Up, Calculator): listed
    // under the keyboard so nothing goes missing.
    readonly property var extras: {
        const drawn = {};
        for (const row of rows)
            for (const key of row)
                if (key[0] !== null)
                    drawn[key[0]] = true;
        const out = [];
        for (const id in keys)
            if (!drawn[id])
                out.push({ id: id, use: keys[id] });
        return out;
    }

    function soft(c, alpha) {
        return Qt.rgba(c.r, c.g, c.b, alpha);
    }

    implicitWidth: maxWidth
    implicitHeight: content.implicitHeight + 2 * pad
    radius: theme.radiusPanel
    color: Qt.rgba(theme.surface.r, theme.surface.g, theme.surface.b, theme.panelOpacity)
    border.color: theme.border
    border.width: theme.borderWidth

    ColumnLayout {
        id: content

        x: board.pad
        y: board.pad
        width: board.width - 2 * board.pad
        spacing: board.gap * 2

        // The held combination and what the two colours mean.
        RowLayout {
            Layout.fillWidth: true
            spacing: board.gap * 4

            Text {
                text: board.heldText
                color: board.theme.text
                font.family: board.theme.fontFamilyMono
                font.pointSize: board.theme.fontSizeTitle
                font.bold: true
            }
            Item {
                Layout.fillWidth: true
            }
            Repeater {
                model: [
                    { label: board.appName, colour: board.appColor },
                    { label: qsTr("Desktop"), colour: board.globalColor }
                ]
                delegate: Row {
                    required property var modelData
                    visible: modelData.label !== ""
                    spacing: board.gap
                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: board.theme.fontSizeSmall
                        height: width
                        radius: 2
                        color: parent.modelData.colour
                    }
                    Text {
                        text: parent.modelData.label
                        color: board.theme.textMuted
                        font.family: board.theme.fontFamily
                        font.pointSize: board.theme.fontSizeSmall
                    }
                }
            }
        }

        Repeater {
            model: board.rows

            delegate: RowLayout {
                id: row

                required property var modelData
                required property int index

                Layout.fillWidth: true
                // The function row stands a little apart, as on the keyboard.
                Layout.bottomMargin: index === 0 ? board.gap * 2 : 0
                spacing: board.gap

                Repeater {
                    model: row.modelData

                    delegate: Rectangle {
                        id: key

                        required property var modelData
                        readonly property string keyId: modelData[0] === null ? "" : modelData[0]
                        readonly property var use: keyId === "" ? undefined : board.keys[keyId]
                        readonly property var appUse: use && use.app ? use.app : []
                        readonly property var globalUse: use && use.global ? use.global : []
                        readonly property bool isHeld: board.held.indexOf(keyId) >= 0
                        readonly property bool isApp: appUse.length > 0
                        readonly property bool isGlobal: globalUse.length > 0
                        readonly property color sideColour: isApp ? board.appColor : board.globalColor

                        Layout.preferredWidth: modelData[2] * board.unit - board.gap
                        Layout.fillHeight: true
                        implicitHeight: Math.max(board.theme.fontSizeBody * (row.index === 0 ? 3.2 : 4.4), face.implicitHeight + 2 * board.gap)
                        visible: true
                        opacity: keyId === "" ? 0 : (isHeld || isApp || isGlobal || board.held.length === 0 ? 1 : 0.4)
                        radius: Math.round(board.theme.radiusPill * 0.8)
                        color: isHeld ? board.theme.text : (isApp || isGlobal ? board.soft(sideColour, 0.16) : board.theme.surfaceHover)
                        border.width: 1
                        border.color: isHeld ? board.theme.text : (isApp || isGlobal ? sideColour : board.theme.border)

                        Column {
                            id: face

                            x: board.gap
                            y: board.gap
                            width: key.width - 2 * board.gap
                            spacing: 2

                            Text {
                                text: key.modelData[1]
                                color: key.isHeld ? board.theme.surface : (key.isApp || key.isGlobal ? key.sideColour : board.theme.textMuted)
                                font.family: board.theme.fontFamilyMono
                                font.pointSize: board.theme.fontSizeSmall
                                font.bold: key.isApp || key.isGlobal
                            }
                            // The full description, wrapped; never elided.
                            Text {
                                width: parent.width
                                visible: text !== ""
                                text: key.isApp ? key.appUse.join(" / ") : key.globalUse.join(" / ")
                                color: board.theme.text
                                wrapMode: Text.Wrap
                                font.family: board.theme.fontFamily
                                font.pointSize: board.theme.fontSizeSmall
                            }
                            // A clash: the desktop's shortcut, which usually
                            // wins, said underneath the app's.
                            Text {
                                width: parent.width
                                visible: key.isApp && key.isGlobal
                                text: "! " + key.globalUse.join(" / ")
                                color: board.globalColor
                                wrapMode: Text.Wrap
                                font.family: board.theme.fontFamily
                                font.pointSize: board.theme.fontSizeSmall
                            }
                        }
                    }
                }
            }
        }

        // Keys the keyboard does not draw: media, power, brightness.
        Flow {
            Layout.fillWidth: true
            visible: board.extras.length > 0
            spacing: board.gap * 2

            Repeater {
                model: board.extras

                delegate: Text {
                    required property var modelData
                    readonly property var all: (modelData.use.app || []).concat(modelData.use.global || [])
                    text: modelData.id + "  " + all.join(" / ")
                    color: board.theme.textMuted
                    font.family: board.theme.fontFamily
                    font.pointSize: board.theme.fontSizeSmall
                }
            }
        }

        Text {
            Layout.fillWidth: true
            visible: board.message !== ""
            text: board.message
            color: board.theme.warning
            wrapMode: Text.Wrap
            font.family: board.theme.fontFamily
            font.pointSize: board.theme.fontSizeSmall
        }
    }
}
