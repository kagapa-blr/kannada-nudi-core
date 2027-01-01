Type Kannada with the Nudi keyboard in every application.

| Your system | Download |
| --- | --- |
| **Windows 10 and 11** | `kannada-nudi-keyboard-@VERSION@-windows-x64.exe` |
| **Ubuntu, Debian, Linux Mint** | `kannada-nudi-keyboard_@VERSION@_amd64.deb` |
| **Fedora** | `kannada-nudi-keyboard-@VERSION@_x86_64.rpm` |

The other files are not needed to use the keyboard: the `.zip` is the Windows program together with the licence, `source` is the source code for developers, and `SHA256SUMS.txt` has the checksums.

### Windows

Double-click the file. Nothing is installed. The Nudi icon appears in the notification area next to the clock.

- **Win+Space** switches between Kannada and English.
- Click the icon for the key chart, right-click it for the menu.
- Windows may show a warning, because the program is not signed. Choose **More info**, then **Run anyway**.

### Ubuntu, Debian and Linux Mint

```sh
sudo apt install ./kannada-nudi-keyboard_@VERSION@_amd64.deb
```

### Fedora

```sh
sudo dnf install ./kannada-nudi-keyboard-@VERSION@_x86_64.rpm
```

On Linux, log out and in again, then add **Nudi** to the input sources of your keyboard settings. **Ctrl+Space** switches between Kannada and English.

Found a problem? Please report it in the [issues](https://github.com/kagapa-blr/kannada-nudi-keyboard/issues).

The keyboard is free software under the [AGPL v3.0](https://github.com/kagapa-blr/kannada-nudi-keyboard/blob/v@VERSION@/LICENSE).
