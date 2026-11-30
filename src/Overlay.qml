// SPDX-FileCopyrightText: 2026 Maik-0000FF
// SPDX-License-Identifier: GPL-3.0-or-later

import QtQuick

// The window the cheat sheet lives in. Display only, and it takes no input at
// all: the keyboard is watched below the compositor, so the keys stay where
// they belong. Nothing here can run a command.
//
// What is drawn is PanelBody, the same item the settings window shows in its
// preview. This file only says where it sits and when.
Window {
    id: win

    // Frameless and transparent, the rounded panel below paints the whole
    // visible surface.
    //
    // WindowTransparentForInput gives the surface an empty input region: the
    // pointer falls straight through to whatever is underneath, so a click can
    // never land on the panel and the focus can never move to it. Together
    // with KeyboardInteractivityNone that makes the panel a pure bystander,
    // which is the whole point: the shortcut it shows has to keep working
    // while it is on screen.
    flags: Qt.FramelessWindowHint | Qt.WindowTransparentForInput
    color: "transparent"

    // The surface goes up as soon as a combination is held, and the panel is
    // drawn on it once it has settled. Nothing is visible in between: the
    // window is transparent and the panel below is kept at nothing until it
    // is on its output and its size is worked out.
    //
    // The two are separate because the wait before showing is the only time
    // there is to learn which output the compositor picked, and that decides
    // how large the panel may be.
    visible: OverlayController.panelPending || OverlayController.panelVisible

    // Whether the surface is on an output and Qt has been told which.
    //
    // Measured: a window that has never been shown already names a screen,
    // and it names the primary one rather than the one the panel lands on. A
    // panel built against that is too large for a smaller output, and the
    // excess is drawn onto the monitor next to it. Until the surface has been
    // mapped, the smallest screen attached stands in, which fits wherever it
    // ends up.
    property bool onItsOutput: false
    onScreenChanged: win.onItsOutput = true
    // The surface has been presented, so the compositor has placed it and
    // what Qt names now is what it is. Needed as well as the signal above,
    // which never comes when the panel lands on the screen Qt guessed.
    onFrameSwapped: win.onItsOutput = true
    onVisibleChanged: if (!win.visible) {
        win.onItsOutput = false;
    }

    // Only the axes the compositor does not size are set here. With the panel
    // spanning an edge the compositor decides that extent, and a width of our
    // own would fight it.
    Binding on width {
        when: !Appearance.spanHorizontal
        value: Appearance.arrangesAsKeyboard ? keyboard.implicitWidth : panel.implicitWidth
    }
    Binding on height {
        when: !Appearance.spanVertical
        value: Appearance.arrangesAsKeyboard ? keyboard.implicitHeight : panel.implicitHeight
    }

    // The panel is measured against the output it is actually on. Under a
    // layer surface the compositor decides which that is, and Qt learns it
    // once the surface has been shown: the first panel after a change of
    // monitor can therefore be measured against the one before it and settle a
    // frame later. The alternative, measuring against the smallest screen
    // attached, never settles wrongly and never uses a wide screen either.
    Theme {
        id: theme
        screenWidth: win.onItsOutput && win.screen ? win.screen.width : Appearance.screenWidth
        screenHeight: win.onItsOutput && win.screen ? win.screen.height : Appearance.screenHeight
    }

    PanelBody {
        id: panel
        anchors.fill: parent
        theme: theme
        // Drawn only when there is something worth looking at: the panel is
        // wanted, the surface is where it will stay, and the type has been
        // settled. Everything before that would be a stutter.
        visible: !Appearance.arrangesAsKeyboard
        opacity: OverlayController.panelVisible && win.onItsOutput && panel.fitted ? 1 : 0
        // Told whether it is being read, which is what decides between
        // searching for a size out of sight and stepping towards one in
        // plain view.
        showing: panel.opacity > 0
        // While a combination is held, the size for the list now standing is
        // worked out off screen instead of stepped towards in front of the
        // reader; see FitProbe.qml. Held until that answer is in or given up
        // on, and no longer.
        awaitsItsSize: probe.waiting
        // The bound here is a display, so a size that does not fit it is
        // lowered until everything is on screen.
        fitsToBounds: true
        // Which way the groups run, measured against the output this window
        // landed on; see Theme.groupsAcross.
        groupsAcross: theme.groupsAcross
        alignsAtStart: Appearance.alignsAtStart
        alignsAtEnd: Appearance.alignsAtEnd
        deeperInSections: Appearance.deeperInSections
        arrangesByModifier: Appearance.arrangesByModifier
        showContinuations: Appearance.showContinuations
        continuations: OverlayController.continuations

        // Along an edge the panel spans, the extent is not a guess: the
        // compositor has set it and the window carries it. Only the axis the
        // panel sizes itself is measured against the screen, and that
        // measurement is deliberately the smallest one attached, which on a
        // wide screen would leave a band along the bottom edge wrapping into
        // rows at a fraction of the room it actually has.
        maxWidth: Appearance.spanHorizontal ? win.width : theme.maxPanelWidth
        maxHeight: Appearance.spanVertical ? win.height : theme.maxPanelHeight
        heldText: OverlayController.subtitle
        message: OverlayController.message
        groups: OverlayController.groups
    }

    // The panel drawn as a keyboard instead of a list; see KeyboardPanel.qml.
    // It has one size for every combination, so there is nothing to fit.
    KeyboardPanel {
        id: keyboard

        anchors.fill: parent
        visible: Appearance.arrangesAsKeyboard
        opacity: OverlayController.panelVisible && win.onItsOutput ? 1 : 0
        theme: theme
        // A keyboard wants width; it takes most of the screen, up to a size
        // where the keys stop growing usefully.
        maxWidth: Math.min(theme.maxPanelWidth, Math.round(theme.fontSizeBody * 120))
        heldText: OverlayController.subtitle
        keys: OverlayController.keys
        appName: OverlayController.appName
        message: OverlayController.message
    }

    // The same panel again, off screen, against the same bound: it reads that
    // and everything else that decides a size off the panel above. It answers
    // with the size the list now standing wants, and the panel above takes
    // that size in one go rather than walking down to it.
    //
    // Every answer is offered, including one that arrives after the wait for
    // it was given up on. What is done with it is the panel's to decide: it
    // takes one only while it is being read, and only downwards.
    FitProbe {
        id: probe

        anchors.fill: parent
        like: panel

        onFound: size => panel.takeTheSizeFound(size)
    }
}
