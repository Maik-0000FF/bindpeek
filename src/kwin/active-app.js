// SPDX-FileCopyrightText: 2026 Maik-0000FF
// SPDX-License-Identifier: GPL-3.0-or-later

// Runs inside KWin and tells bindpeek which application has focus, by the
// name of its desktop file. Only reads: it never moves, focuses or changes a
// window. The names below must match ActiveApp.h.

function report() {
    const window = workspace.activeWindow;
    const desktopFileName = (window && window.desktopFileName) || "";
    callDBus("io.github.bindpeek", "/ActiveApp", "io.github.bindpeek.ActiveApp",
             "setActiveApp", desktopFileName);
}

workspace.windowActivated.connect(report);
report();
