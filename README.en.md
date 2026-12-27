# SSH Desk 1.9

[简体中文](README.md) · **English** · [MIT](LICENSE)

[![CI](https://github.com/minelogy-dev/SSH-Desk/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/minelogy-dev/SSH-Desk/actions/workflows/ci.yml)

SSH Desk is a Qt 6 desktop editor for OpenSSH client configuration. Edit `Host` and `Match` blocks in a form or work directly in the source file. Keep local, WSL and remote SSH folders together in the sidebar. The default file is `~/.ssh/config` or `%USERPROFILE%\.ssh\config` on Windows.

## Download and run

Open the latest successful `main` build in [GitHub Actions](https://github.com/minelogy-dev/SSH-Desk/actions/workflows/ci.yml?query=branch%3Amain) and download the file you need under **Artifacts**. Packages are kept for 14 days.

| Platform | Architecture | Installer | Single executable | Archive |
| --- | --- | --- | --- | --- |
| Windows | x64, ARM64 | `*-setup.exe` | `*-portable.exe` | `.zip` |
| macOS 13 or later | Intel, Apple silicon | `.pkg` | `*-portable` | `SshDesk.app` in a `.zip` |
| Linux | x86_64, aarch64 | `.deb`, `.rpm` | `.AppImage` | `AppRun` in a `.tar.xz` |

- **Choose an architecture.** For 64-bit Intel and AMD CPUs, look for x64, x86_64 or amd64. For Apple silicon and other 64-bit ARM CPUs, choose arm64 or aarch64.
- **Windows.** The installer creates a Start menu shortcut and an entry in Windows Settings for uninstalling. Double-click the portable executable to run it. If you choose the ZIP, extract it first and keep `SshDesk.exe` next to the DLLs and `platforms` folder.
- **macOS.** Open the PKG or move the unzipped app to Applications. Use `chmod +x` on the downloaded single executable. CI uses ad hoc signing. These builds have no Apple Developer ID signature or notarization, so macOS may block them.
- **Linux.** On Debian and Ubuntu, use `sudo apt install ./filename.deb`. On Fedora, use `sudo dnf install ./filename.rpm`. Replace the filename with your download. Make the AppImage executable with `chmod +x` and run it. Add `--appimage-extract-and-run` if FUSE is unavailable. You can also unpack the tarball and run `./SSH-Desk/AppRun`.

The portable Windows and macOS executables unpack the app and its Qt libraries into a private temporary folder and clean it up on normal exit. Both installed and portable builds use your account’s preferences and SSH configuration. Linux installers use system Qt, while the portable builds include Qt. Older distributions may lack runtime libraries required by the Ubuntu 24.04 builds.

### Add your first host

1. Select **Add host** and give it an alias such as `build`.
2. Paste `dev@server.example.org:2222` into **Address** and select **Split address**. You can review any conflict with the current user or port.
3. Choose an **SSH key** if needed. To connect through another host, select an existing alias under **Jump host**.
4. Select **Check** to review problems. Select a finding and use **Go to line** to inspect it. **Save** writes your edits to disk. **Copy command** only copies text to the clipboard.

### Offline checks and input assistance

**Check** works on the text in the editor. It does not contact servers, resolve DNS names, run commands or expand `Include` files. It cannot verify connectivity, key validity or how another OpenSSH version will interpret the file.

Port numbers, counts and octal masks have input constraints. Options with a fixed set of values show their meaning alongside the raw value. Selecting **IPv6 only (inet6)** writes `inet6`.

Port forwarding, jump hosts, timeouts and keepalives have separate fields with a live preview. Use **Enter raw value** for a chain of jump hosts, a socket path or a duration such as `1h30m`.

Saving checks changed lines for known syntax errors. Repeated options, a jump host pointing to itself and conflicting proxy settings appear as advice. Unknown extensions in an existing file can be preserved.

### SSH options

- Under **Hosts → SSH options**, configured options stay visible in file order. Expand the list to search all available options. Common fields at the top stay in sync with the first matching entry.
- Hover over a circled question mark to see what an option does. Search by keyword or description, for example `keepalive` or `port forwarding`. Configured entries stay visible while you search.
- Select **Add option** to search or type a new or platform-specific directive. A single line can contain multiple arguments, quotes and placeholders.
- Select an entry to edit or delete it. Right-click to move it up or down. Repeated `IdentityFile` and `LocalForward` entries are separate. Editing one preserves nearby entries and inline comments.
- **SSH key** offers existing `IdentityFile` paths and likely private keys from the selected folder. Suggestions exclude `.pub` files. A matching private key appears under its own name. Suggestions use filenames only. Existing public key references are preserved and you can enter or clear a path manually.

### Global settings and Match rules

**Global** covers the lines before the first `Host` or `Match`. A `Host *` block stays under **Hosts**.

Choose **Add Match rule**, then **Add condition**. For example, set **Host name** to `*.example.org` and **Remote user** to `deploy,admin`. Both conditions must match. Select **Not** to negate an individual condition.

The trash icon beside a condition removes that row. The top trash icon asks for confirmation before removing the whole block. Watch the live preview, switch to **Enter raw value** to edit the text after `Match`, or return with **Use fields**. Rules with unknown extensions or more than 128 conditions stay in raw mode. SSH Desk treats `exec` as text. Only run OpenSSH with configuration you trust.

The catalog includes 117 descriptions in English and Simplified Chinese. It draws on the [OpenSSH client manual](https://man.openbsd.org/ssh_config.5) and includes platform extensions and older names. Client support varies. You can still edit and save custom options without a built-in description.

### Settings

Open **Settings** at the bottom left.

- **Theme** supports Light, Dark and System. Preview changes immediately. **Apply** keeps them. **Cancel**, Esc and the close button restore the previous theme. When Qt receives appearance changes, System follows them automatically. Qt 6.4 reads the system theme at startup.
- **Language** defaults to the system language. Chinese systems use Simplified Chinese and others use English. You can switch languages without losing edits or undo history. The Windows file picker uses the Windows display language for its native controls.
- **Source** lets you adjust font size and line numbers. **Default view** applies the next time you open a file. A nonempty file with only comments or global options opens in the source editor.

Select **Reset** and then **Apply** to restore these preferences. Saved folders stay in place. Preferences are stored separately from your SSH configuration.

### Window and editor

The title bar shows the file name and save status. Drag a blank area to move the window or double-click to maximize or restore it. Drag an edge or corner to resize. The top-right controls minimize, maximize and close the window.

Settings, remote connections, new files, confirmations and error dialogs share the same theme, language and draggable title bar. File and folder pickers use native system dialogs.

- File names without an extension get `.conf`, except for `config`. Open an existing file with the same name or correct an invalid name in place.
- **Cancel** is the default when deleting a host or removing a folder. Removing a folder only removes its sidebar entry.
- If there are unsaved edits, choose **Save**, **Discard** or **Cancel**. Esc and the close button keep your edits and cancel the pending action.

The source editor loads on demand and highlights visible lines. Form edits record only the changed text, so you can still undo and redo after switching to **Source**.

### Open a WSL folder on Windows

1. Select **Add local / WSL folder** to open the Windows folder picker.
2. Choose **Open WSL Folder** and pick Ubuntu-26.04 or another distribution. A single installed distribution opens directly. You can also use the Linux entry in File Explorer.
3. Open `home`, your Linux user folder and `.ssh`. Choose **Select Folder**. If the folder is missing, run `mkdir -p -m 700 ~/.ssh` in that distribution first.
4. The sidebar marks the folder as WSL. Check the title bar path before editing. Files are read and written as the distribution’s default user.

The picker accepts both `\\wsl.localhost\Ubuntu-26.04\home\yourname\.ssh` and `\\wsl$\Ubuntu-26.04\home\yourname\.ssh`. Browse from the distribution root and select a folder your Linux account owns. SSH Desk uses `wsl.exe` for file access. You do not need an SSH server in WSL. See [Microsoft’s guide to WSL file systems](https://learn.microsoft.com/windows/wsl/filesystems).

### Open a remote SSH folder

Use **Add SSH folder**. Selecting a saved remote folder opens a form. Only **Connect and open** starts a connection to that folder. New settings take effect on success. If a connection fails, you can correct the form and retry.

1. Leave **SSH config file** blank to use OpenSSH defaults, or **Browse** for an existing file. From a saved local or WSL config, **Use current file** selects the on-disk file and can fill in the selected host alias. Providing a config file is equivalent to [ssh -F](https://man.openbsd.org/ssh#F). Only select a file you trust. OpenSSH may run commands from that file when connecting.
2. Under **Destination**, choose an alias or enter a host such as `dev@server.example.org`. The list includes simple aliases declared in the file and omits wildcards and duplicates. Enter aliases from `Include` files manually. OpenSSH evaluates the configuration when connecting.
3. Leave **Port** blank to inherit the configuration, usually port 22, or enter an override from 1 to 65535. **Remote folder** accepts `~/.ssh`, `~/work/config.d` or an absolute path.
4. Leave **SSH key** blank, choose a suggested private key or enter a path. To use a `.pub` file, load the corresponding private key into `ssh-agent`. Use `ssh-add` for passphrase-protected keys. Selecting an identity adds `-i` and `IdentitiesOnly=yes` while retaining existing `IdentityFile` entries. See [OpenSSH identity files](https://man.openbsd.org/ssh#i).
5. Select **Connect and add**. SSH Desk stores file paths and reads the files again on later connections. Startup opens only a local folder.

On Windows, both file pickers offer **Open WSL Folder**. Selecting a WSL file uses that distribution’s OpenSSH client and home directory. If both paths are set, keep them on Windows or in the same WSL distribution. Verify and trust the server’s host key in the appropriate environment first. Login must work without prompts. SSH Desk does not save passwords or key material or automatically trust unknown hosts.

The remote host needs Linux or macOS with `/bin/sh`, common shell tools and `sha256sum` or `shasum`. Each remote operation opens its own connection. No Python or additional service is required. SFTP-only servers and interactive password or verification prompts are unsupported.

### Files and editing rules

- The sidebar lists `config` and regular `*.conf` files directly inside the selected folder. Names can contain Chinese and English letters, digits, spaces, underscores, dots and hyphens. An empty folder shows a pending `config`. Use **+** to create another file and **×** to forget a folder.
- Each folder is independent. To load snippets, add `Include ~/.ssh/config.d/*.conf` near the beginning of the relevant main config. You can also use `ssh -F /path/to/config my-host`. See [OpenSSH configuration order](https://man.openbsd.org/ssh_config).
- New rules go before existing `Host` and `Match` blocks. Use the controls at the top right to copy a command, jump to the source or delete a block and all its options.
- **Source** edits the entire file. SSH Desk checks changes before saving. Verify the effective configuration in the target environment.
- The editor handles UTF-8 files up to 1 MiB and supports LF and CRLF. Mixed line endings are normalized. It edits regular files and folders owned by your account, avoids writing through links and does not request elevated privileges.
- Saving stages a temporary file and compares the original before replacing it. If the file changed elsewhere, save stops and your edits remain in the window. Copy your changes from **Source** before reloading and merging. There is no persistent version history.
- New writes on Linux, macOS, WSL and remote hosts use mode `0600`. Local Windows files inherit folder permissions.
- **Shortcuts** include Ctrl+S to save, Ctrl+N for a new host or Match rule and Ctrl+F to search. Use Command on macOS.

## Build from source

Use CMake 3.21 or newer, a C++17 compiler and Qt 6.4 or newer with Widgets, Concurrent and Test. Pass `-DBUILD_TESTING=OFF` to omit tests. On Windows, use an MSVC developer shell that matches your Qt architecture and put the Qt `bin` folder on PATH for testing. Ubuntu provides `qt6-base-dev` and `qt6-qpa-plugins`.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="/path/to/Qt"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
```

Omit `CMAKE_PREFIX_PATH` if CMake already finds Qt. On Windows, [windeployqt](https://doc.qt.io/qt-6/windows-deployment.html) can gather the Qt runtime. Use [Qt 6.10 or newer](https://doc.qt.io/qt-6.10/supported-platforms.html) with the macOS 26 SDK. On macOS, `sh scripts/macos.sh` builds, tests and packages the app using [macdeployqt](https://doc.qt.io/qt-6/macos-deployment.html). On Ubuntu, install `dpkg-dev` and run `cd build && cpack -G DEB` to create a Debian package.

### Continuous integration

[CI](https://github.com/minelogy-dev/SSH-Desk/blob/main/.github/workflows/ci.yml) runs on pushes and pull requests to `main`. You can also select **Run workflow** in GitHub Actions. The six jobs build and test natively on Windows, Ubuntu and macOS. Windows uses Qt 6.8.3, macOS uses Qt 6.10.3 and Ubuntu uses system Qt. Package checks start the app with `--version` and exit before opening any configuration. CI needs no SSH keys or remote server.

### Maintain translations

English strings use `Desk::tr()`. The Simplified Chinese translation lives in `i18n/sshdesk_zh_CN.ts`. The compiled `.qm` ships as a Qt resource. Use Qt 6 Linguist when changing translations. Save your edits in Linguist before running the last command, then rebuild the app.

```sh
lupdate src -locations none -no-obsolete -source-language en -target-language zh_CN -ts i18n/sshdesk_zh_CN.ts
linguist i18n/sshdesk_zh_CN.ts
lrelease -compress i18n/sshdesk_zh_CN.ts
```

### Tests

Tests use temporary folders and cover Match criteria, key suggestions, host edits, option preservation, paths, save conflicts, language and theme changes, dialog controls, preferences and undo. Optional WSL and remote tests leave randomly named config snippets in the specified folder for inspection. Use a disposable directory.

| Optional environment variable | Purpose |
| --- | --- |
| `SSH_DESK_WSL_TEST_DIR` | Full UNC path to a temporary WSL folder on Windows |
| `SSH_DESK_ALLOW_REMOTE_TEST` | Remote tests require `1` and an explicit remote test directory |
| `SSH_DESK_REMOTE_TEST_DIR` | Absolute path to a temporary folder on the server |
| `SSH_DESK_TEST_HOST`, `SSH_DESK_TEST_PORT` | Remote host or alias and port, with 0 inheriting the configuration |
| `SSH_DESK_TEST_CONFIG`, `SSH_DESK_TEST_IDENTITY` | Optional absolute paths to the client config and identity file |
| `SSH_DESK_SCREENSHOTS` | Existing folder for UI screenshots |

The default suite evaluates a fixed local fixture with `ssh -G -F` without contacting a server. The Windows picker was also checked manually with a disposable Ubuntu-26.04 folder on Windows 11. CI does not use your WSL folders.

## License

SSH Desk is available under the [MIT License](LICENSE). Bundled third-party components keep their own licenses. See the [Qt notices](https://github.com/minelogy-dev/SSH-Desk/tree/main/third_party/qt) for details.
