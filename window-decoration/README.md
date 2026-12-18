<p align="center"><img src="hello_icon.png" alt="hello" width="100" height="100"></p>

<h1 align="center">hello.</h1>

**hello** is a kwin window decoration, which aims to mimic macOS' appearance, but with **power ups**.

It also works great with the ![hello shaders](https://github.com/n4n0GH/hello/tree/master/kwin-effects) KWin effects.

## Preview

![](screenshot.png?raw=true)

Looks great  with light and dark color schemes. Shown here with ![Arc](https://github.com/PapirusDevelopmentTeam/arc-kde) and ![Arc-Dark](https://github.com/PapirusDevelopmentTeam/arc-kde) color schemes.

| Feature | Screenshot |
| --- | --- |
| Titlebars can use the color supplied by your system's color scheme... | ![](regularcolors.png?raw=true) |
| ...or match the window color of your color scheme... | ![](colormatching.png?raw=true) |
| ...or manually use a custom color picker to paint the titlebar and perfectly match even GTK applications! | ![](perfectcolor.png?raw=true) |
| Shadows and highlight lines make sure you don't lose track of your windows in low contrast environments. | ![](low_contrast.png?raw=true) |
| Embrace flat design, or use gradients and a titlebar separator; your choice! BreezewayMod will use your chosen color profile to bring you a smooth interface that fits _your_ desktop. |  ![](gradients.png?raw=true) |
| A nice, clean settings page gives you granular control over the theme's features. | ![](settings.gif?raw=true) |
| Take customization to the next level with window specific settings, enabling you to mix and match settings and colors just the way you like it. | ![](window_settings.png?raw=true) |
| Support for HiDPI screens comes out of the box as well. Just increase size of titlebar, buttons and border radius and you're all set. | ![](hidpi.png?raw=true)
| Hovering over window buttons reveals additional icons. You can choose to also always show the icons. | ![](buttonicons.png?raw=true) |

## Building and Installation

The decoration is built together with the rest of hello. on Plasma 6, see the [main README](../README.md#installation). It uses the KDecoration3 border radius API, so it needs Plasma 6.6 or newer (developed against 6.8).

After installing, select it in System Settings under *Colors & Themes > Window Decorations*. The pencil icon on the hello entry opens the settings page.

## FAQ

**Q: I can see this theme in the KDE store, but I can't install it through KDE's settings menu, what's up with that?**

A: The KDE store is meant to provide easy access to Aurorae themes and KDE's settings menu is pretty good at downloading those themes and moving them around. BreezewayMod is written in C++ and not using the Aurorae engine. Sorry to say, but you're going to have to get your hands dirty in the terminal.

**Q: Why is blur not enabled by default on this theme?**

A: There's a massive ongoing issue with the KDecoration2 framework which will treat the titlebar - and windows in general - as if they had 90° corners, i.e. perfectly rectangular shapes. This leads to something I call "blur bleed", which enables you to see the blur effect being rendered _underneath_ the window when your theme uses rounded corners. This affects regular Aurorae themes and QML themes alike. Read more about it on the KDE bugtracker: https://bugs.kde.org/show_bug.cgi?id=395725

| Description | Showcase |
| --- | --- |
| This glitch in action. | ![](sierrabreeze.png?raw=true) |
| BreezewayMod doesn't have that problem because it doesn't rely on blur features until KDecoration2 gets fixed. | ![](hello.png?raw=true) |

**Q: But I really don't care about the glitches, I just want blur! How can I do this?**

A: Find the `hello.json` file inside the `kdecoration` directory. [On line 12](https://github.com/n4n0GH/hello/window-decoration/blob/master/kdecoration/breezeway.json#L12) you switch out `"blur": false,` with `"blur": true,` and then compile the theme according to the instructions. 

**Q: Does this work on Wayland?**

A: Yes. The Plasma 6 port was developed and tested on Wayland.
