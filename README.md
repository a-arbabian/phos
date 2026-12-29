# Phos

Phos is an independent reimplementation of the paper-like display filter from **Phos Lite for macOS**, built for **KDE Plasma on Wayland**. This Linux project is unaffiliated with the developers of Phos Lite.

Pick Paper, Color, Sunset, Amber or Ember from the tray, then adjust tone, ink, grayscale, grain and dimming across your desktop.

Phos runs locally. The KWin effect generates its own static paper texture and processes only the regions KWin repaints. No external assets or accounts are required.

## Requirements

- KDE Plasma Wayland with OpenGL compositing and the systemd user service `plasma-kwin_wayland.service`. Tested on CachyOS with KWin 6.8.4. Other KWin versions can have incompatible effect APIs.
- A C++20 compiler, CMake 3.22+, pkg-config, KWin development headers matching your session, Qt 6, KDE Frameworks 6, LayerShellQt and libepoxy.
- An SDR display. The shader runs on sRGB and gamma 2.2 render targets. All matching outputs use the same settings.

On Arch Linux or CachyOS with an up-to-date Plasma desktop, install the build and runtime dependencies with

```sh
sudo pacman -S --needed base-devel cmake git kwin qt6-base qt6-declarative qt6-svg qt6-tools \
  kconfig kcoreaddons kwindowsystem kstatusnotifieritem kservice layer-shell-qt libepoxy
```

## Try it

```sh
git clone https://github.com/a-arbabian/phos.git
cd phos
./demo
```

The demo builds the app and opens a sample page in a nested KWin session. Press Escape to close it. No installation or desktop changes are needed. Run `./demo --test` for a virtual display smoke test.

## Install

From the source directory, run **as your normal desktop user**.

```sh
./install-user
```

Save your work, sign out of Plasma and sign back in. Click the gold sunset icon in the system tray or launch **Phos** from the application menu. The installer builds against your local KWin libraries. Repeat the install after a KWin ABI change.

| Action | Result |
| --- | --- |
| Left-click the tray icon | Show or hide the controls |
| Middle-click | Toggle the filter |
| Right-click | Open the menu or quit the tray |
| Escape | Hide the controls |

The tray and filter start independently. **Enable at sign-in** controls the filter. KDE's **System Settings → Autostart** controls the tray. Quitting the tray leaves the filter running. Disable the effect for color-critical work or to allow direct scanout during gaming.

## Remove

Quit the tray, then run `./uninstall-user` and sign out and back in. This removes the user plugin, launcher, autostart file and KWin service drop-in. Slider settings remain in `~/.config/grappa/paper.conf`. The original internal ID `grappa` keeps earlier installations compatible.

If the plugin prevents login after a KWin update, switch to a text console, sign in and run `kwriteconfig6 --file kwinrc --group Plugins --key grappaEnabled --type bool false` before starting Plasma again.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
