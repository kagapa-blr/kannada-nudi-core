# Kannada Nudi Keyboard

The Nudi keyboard in C++ for Windows and Linux. All systems use the same typing
rules (`src/core`), which follow the original Windows script. On Linux it works as
a normal IBus input method in GTK and Qt applications.

It can be installed together with the
[Nudi Kacheri Suite](https://github.com/kagapa-blr/Nudi-Kacheri-Suite), which has
its own copy of the keyboard.

## License

Kannada Nudi is released under the GNU Affero General Public License version 3
only (AGPL-3.0-only). See [LICENSE](LICENSE) for the project notice and source
publication requirements.

## Download and install

1. Open the latest GitHub Release.
2. Download the file for your system:
	- Windows 10 and 11: `kannada-nudi-keyboard-<version>-windows-x64.exe`. Double-click it;
	  nothing is installed, so the next steps are not needed. See [Windows](#windows).
	- Debian, Ubuntu, and Linux Mint: `kannada-nudi-keyboard_1.0.2_amd64.deb`
	- Fedora and other RPM-based distributions: `kannada-nudi-keyboard-1.0.2_x86_64.rpm`
3. Install it. An older `kannada-nudi` package is replaced automatically:

```sh
sudo apt install ./kannada-nudi-keyboard_1.0.2_amd64.deb
```

On Fedora or another RPM-based distribution, install the RPM with:

```sh
sudo dnf install ./kannada-nudi-keyboard-1.0.2_x86_64.rpm
```

4. Ensure the user IBus daemon is running:

```sh
ibus-daemon --panel disable --xim --daemonize
```

If you already have a session running, you can also use:

```sh
ibus restart
```

Select Nudi in the current IBus session:

```sh
ibus engine nudi-keyboard
```

5. Confirm the engine is available:

```sh
ibus list-engine | grep -i nudi
```

You should see output similar to:

```text
nudi-keyboard - Nudi Kannada Keyboard
```

## Switch between Nudi and English

On Linux, press **Ctrl+Space** in any application to switch between Kannada and
English. On Windows, press **Win+Space**.

The Nudi Editor starts Nudi automatically. While the editor is focused, press
**Win+Space** to switch between Nudi Kannada and the US English keyboard.
The same toggle is available from the Engine menu. This changes the active
IBus engine; it does not stop the shared IBus session. When the last editor
window closes, the editor restores the engine that was active before launch.

On Linux desktops that reserve Win+Space for switching input sources, the
desktop may handle the shortcut before the editor sees it. Ubuntu GNOME
reserves it by default. Change the “Switch to next input source” shortcut in
Settings → Keyboard → Keyboard Shortcuts → Typing to a different key
combination (or disable it) to use Win+Space in the editor.

To select Nudi manually outside the editor:

```sh
ibus-daemon --panel disable --xim --daemonize
ibus engine nudi-keyboard
```

To select US English manually:

```sh
ibus engine xkb:us::eng
```

To stop the IBus session completely:

```sh
ibus exit
```

Runtime diagnostics are written to the per-user XDG state directory at
`~/.local/state/kannada-nudi/YYYY-MM-DD/`. Each desktop user has a separate
`engine-UID.log` file; the logs record starts and errors only, never
the typed text.

To inspect the latest log:

```sh
ls -ltr ~/.local/state/kannada-nudi/"$(date +%F)"
tail -f ~/.local/state/kannada-nudi/"$(date +%F)"/engine-"$(id -u)".log
```

## Use it in Ubuntu

Open:

Settings → Keyboard → Input Sources

Then:

1. Click the `+` button
2. Choose `Kannada`
3. Select `Nudi Kannada Keyboard`
4. Start typing in Kannada

This works in supported Linux apps as a standard IBus input method.

## Reboot and session restore

The Nudi Editor is a normal desktop application, not a system service or
login autostart program. When the editor opens, it automatically tries to
start/select the Nudi engine. If IBus is still starting, it retries in the
background. Win+Space toggles between Nudi and US English. When the last
editor window closes, it restores the IBus engine that was active before Nudi;
it does not stop the shared IBus daemon.

If Ubuntu offers to relaunch the editor after a crash or restores it after
reboot, let the desktop finish starting. To stop a repeated crash loop, clear
the crash dialog's “Relaunch this application” option, dismiss it, and start
`Kannada Nudi Editor` again from the application menu when needed.

If the editor still fails to open, collect the session diagnostics and start
it from a terminal:

```sh
ibus status
G_MESSAGES_DEBUG=all nudi-editor 2>nudi-editor.log
```

Do not run the editor with `sudo`; IBus belongs to the logged-in desktop user.

## Local package install

If you are testing a local build instead of a GitHub release, install it the same way:

```sh
sudo apt install ./kannada-nudi-keyboard_1.0.2_amd64.deb
ibus-daemon --panel disable --xim --daemonize
```

## Launch the built-in editor

You can also launch the included editor for testing the keyboard logic directly:

```sh
nudi-editor
```

The editor starts Nudi automatically and provides a tabbed UTF-8 text editor
for validating keyboard behavior.

For the complete user walkthrough and troubleshooting steps, see [docs/USER_GUIDE.md](docs/USER_GUIDE.md).
For release, RPM, dependency, and artifact guidance, see [docs/PACKAGING.md](docs/PACKAGING.md).

## Developer build

Install build dependencies and build the package:

```sh
sudo apt install build-essential cmake debhelper-compat \
	libglib2.0-dev libgtk-3-dev libibus-1.0-dev pkg-config ibus
./build-linux-package.sh
```

The script also supports the following development commands:

```sh
./build-linux-package.sh check      # show the tools and libraries with versions
./build-linux-package.sh test       # build from the current tree and run CTest
./build-linux-package.sh clean      # remove build/ and output/
./build-linux-package.sh uninstall  # purge the installed Debian package
./build-linux-package.sh reinstall  # uninstall, clean, rebuild, test, install
```

The `test` command runs every test registered with CTest, including the
composer tests and the IBus registration contract check.

On Windows, use PowerShell. Any Visual Studio with the C++ tools will do:

```powershell
.\build-windows.ps1                # build, test and package
.\build-windows.ps1 -Clean         # the same from the beginning
.\build-windows.ps1 -Check         # only show the tools and libraries with versions
```

The script runs the tests and writes the program to
`build-artifacts/kannada-nudi-keyboard-<version>-windows-x64.exe`, and a zip with the
program and the licence.
Close a keyboard that runs from `build-windows` before you build again.

All tools and libraries are listed in the
[developer guide](docs/DEVELOPER_GUIDE.md#tools-and-libraries).

## Windows

Start the downloaded `.exe`, or `nudi-keyboard.exe` from the zip. It needs no installation and types Kannada in every
application.

- **Win+Space** switches between Kannada and English.
- Click the Nudi icon in the notification area for the key chart, right-click it
  for the menu. The icon is grey while you type in English.
- `nudi-keyboard.exe --show` opens the key chart at the start.

## Typing

| Keys | Text |
| --- | --- |
| `krfnAqk` | ಕರ್ನಾಟಕ |
| `k f k` | ಕ್ಕ |
| `r f y`, `r F y` | ರ್ಯ, ರ‍್ಯ |
| `r X`, `L X`, `s X` | ಱ, ೞ, ಽ |
| `1 2 3` | ೧೨೩ |
| `1 2 3` with Scroll Lock | 123 |
| Letters with Caps Lock | English letters |

The full list is in [docs/nudi-mapping-reference.txt](docs/nudi-mapping-reference.txt).
