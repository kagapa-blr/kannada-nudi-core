<p align="center">
  <img src="resources/icons/nudi.png" alt="Nudi logo" width="96" />
</p>

<h1 align="center">Kannada Nudi Keyboard · ನುಡಿ ಕೀಬೋರ್ಡ್</h1>

<p align="center">Type Kannada with the Nudi keyboard layout in every application.</p>

<p align="center">
  <a href="https://github.com/kagapa-blr/kannada-nudi-keyboard/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/kagapa-blr/kannada-nudi-keyboard?label=release&color=d71920" /></a>
  <img alt="Platforms: Windows and Linux" src="https://img.shields.io/badge/platforms-Windows%20%7C%20Linux-ffcd00" />
  <a href="LICENSE"><img alt="License: AGPL v3.0" src="https://img.shields.io/badge/license-AGPL%20v3.0-blue" /></a>
</p>

<p align="center">
  <a href="https://github.com/kagapa-blr/kannada-nudi-keyboard/releases/latest"><b>Download</b></a> ·
  <a href="docs/USER_GUIDE.md">User guide</a> ·
  <a href="docs/DEVELOPER_GUIDE.md">Developer guide</a> ·
  <a href="https://github.com/kagapa-blr/kannada-nudi-keyboard/issues">Report a problem</a>
</p>

The Nudi keyboard types Kannada in Unicode, so the text can be used in documents, e-mail and websites. It is free, works without an internet connection, and follows the same typing rules on Windows and Linux.

It is developed and maintained by **KANNADA GANAKA PRATISTHANA** (ಕನ್ನಡ ಗಣಕ ಪ್ರತಿಷ್ಠಾನ).

> **ಕನ್ನಡದಲ್ಲಿ:** ನುಡಿ ಕೀಬೋರ್ಡ್ ವಿಂಡೋಸ್ ಮತ್ತು ಲಿನಕ್ಸ್‌ನಲ್ಲಿ ಕನ್ನಡ ಟೈಪ್ ಮಾಡಲು ಉಚಿತ, ಮುಕ್ತ ಮೂಲ ಕೀಬೋರ್ಡ್.

<p align="center">
  <img src="docs/images/key-chart.png" alt="Key chart of the Nudi keyboard on Windows" width="664" />
</p>

## Install

Download the file for your computer from the [latest release](https://github.com/kagapa-blr/kannada-nudi-keyboard/releases/latest). All packages are for 64-bit computers.

| System | File | How to start |
| --- | --- | --- |
| Windows 10 or 11 | `kannada-nudi-keyboard-<version>-windows-x64.exe` | Double-click it. Nothing is installed. |
| Ubuntu, Debian or Linux Mint | `kannada-nudi-keyboard_<version>_amd64.deb` | `sudo apt install ./kannada-nudi-keyboard_<version>_amd64.deb` |
| Fedora | `kannada-nudi-keyboard-<version>_x86_64.rpm` | `sudo dnf install ./kannada-nudi-keyboard-<version>_x86_64.rpm` |

**Windows:** the program is not digitally signed yet, so Windows may show a warning. Download it only from this repository's releases page, then choose **More info → Run anyway**.

**Linux:** log out and in again after the installation. Then open **Settings → Keyboard → Input Sources**, click **+**, and choose **Kannada → Nudi Kannada Keyboard**. The [user guide](docs/USER_GUIDE.md) has more detail and help with problems.

The [Nudi Kacheri Suite](https://github.com/kagapa-blr/Nudi-Kacheri-Suite) has its own copy of the keyboard. On Linux, both can be installed together.

## Use

| | Windows | Linux |
| --- | --- | --- |
| Switch between Kannada and English | **Win+Space** | **Ctrl+Space** |
| Key chart | Click the Nudi icon next to the clock | **Help** in the Kannada Nudi Editor |
| Close the keyboard | Right-click the icon, then **Exit** (ನಿರ್ಗಮಿಸಿ) | Choose another input source |

The icon on Windows is grey while you type in English.

### Typing

| Keys | Text |
| --- | --- |
| `krfnAqk` | ಕರ್ನಾಟಕ |
| `k f k` | ಕ್ಕ |
| `r f y`, `r F y` | ರ್ಯ, ರ‍್ಯ |
| `r X`, `L X`, `s X` | ಱ, ೞ, ಽ |
| `1 2 3` | ೧೨೩ |
| `1 2 3` with Scroll Lock | 123 |
| Letters with Caps Lock | English letters |

All combinations are in the [mapping reference](docs/nudi-mapping-reference.txt).

## Build from source

```sh
git clone https://github.com/kagapa-blr/kannada-nudi-keyboard.git
cd kannada-nudi-keyboard
```

**Windows** (Visual Studio C++ tools and CMake):

```powershell
.\build-windows.ps1 -Check   # shows the tools and libraries with versions
.\build-windows.ps1          # builds, tests and packages; the result is in build-artifacts
```

**Ubuntu** (installs missing build packages, asks for your password):

```sh
./build-linux-package.sh check      # shows the tools and libraries with versions
./build-linux-package.sh build      # builds the package; the result is in output
./build-linux-package.sh run        # builds, tests, installs and starts the keyboard
./build-linux-package.sh reinstall  # the same, after removing the installed package
```

| Folder | Content |
| --- | --- |
| `src/core/` | Typing rules in C++17, the same on every system |
| `src/platform/windows/` | Windows program with tray icon and key chart |
| `src/platform/linux/` | IBus input engine and the Kannada Nudi Editor |
| `tests/` | Typing tests, compared with the original Windows keyboard |
| `packaging/`, `debian/` | Fedora and Ubuntu packages |

More detail:

- [Developer guide](docs/DEVELOPER_GUIDE.md): structure, [tools and libraries](docs/DEVELOPER_GUIDE.md#tools-and-libraries), tests
- [Packaging](docs/PACKAGING.md): packages and releases

## Get involved

- **Found a problem or have an idea?** Open an [issue](https://github.com/kagapa-blr/kannada-nudi-keyboard/issues). Include your operating system, the keyboard version, the keys you pressed and the text that appeared.
- **Want to contribute code?** Open a pull request. The typing tests must pass.

Contributions must be compatible with the project's AGPL v3.0 licence.

## License

Copyright (C) 2026 KANNADA GANAKA PRATISTHANA (ಕನ್ನಡ ಗಣಕ ಪ್ರತಿಷ್ಠಾನ) and contributors.

The Kannada Nudi Keyboard is licensed under the GNU Affero General Public License, version 3 only (AGPL-3.0-only). The full text is in [LICENSE](LICENSE). The source code of every release is attached to it as `kannada-nudi-keyboard-<version>-source.tar.gz`.
