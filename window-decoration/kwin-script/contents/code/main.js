/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * "hello. Window Settings…" in the window menu (the titlebar's right-click menu, Alt+F3):
 * opens the window specific overrides of the hello. window decoration for that window.
 * The helper behind org.kde.hello.WindowSettings shows them; the session bus starts it.
 */

registerUserActionsMenu(function (window) {
    // nothing to set for windows without a titlebar from the decoration
    if (window.noBorder) {
        return null;
    }

    return {
        text: "hello. Window Settings…",
        triggered: function () {
            callDBus("org.kde.hello.WindowSettings", "/WindowSettings", "org.kde.hello.WindowSettings", "configure",
                     window.resourceName, window.resourceClass, window.caption);
        }
    };
});
