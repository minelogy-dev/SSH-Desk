# SSH Desk 1.9

**简体中文** · [English](README.en.md) · [MIT](LICENSE)

[![CI](https://github.com/minelogy-dev/SSH-Desk/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/minelogy-dev/SSH-Desk/actions/workflows/ci.yml)

用 C++17、Qt 6 Widgets 和 CMake 编写的 OpenSSH 客户端配置编辑器。默认管理当前用户的 `~/.ssh/config`。Windows 对应 `%USERPROFILE%\.ssh\config`。可以在左侧保存多个本机、WSL 和 SSH 远程目录。

## 快速使用

从 [GitHub Actions](https://github.com/minelogy-dev/SSH-Desk/actions/workflows/ci.yml?query=branch%3Amain) 选择主分支最近一次通过的构建，在 **Artifacts** 下载对应平台的文件。构建包保留 14 天。

| 平台 | 架构 | 安装版 | 单文件便携版 | 解压运行 |
| --- | --- | --- | --- | --- |
| Windows | x64、ARM64 | `*-setup.exe` | `*-portable.exe` | `.zip` |
| macOS 13 及以上 | Intel、Apple 芯片 | `.pkg` | `*-portable` | `.zip` 中的 `SshDesk.app` |
| Linux | x86_64、aarch64 | `.deb`、`.rpm` | `.AppImage` | `.tar.xz` 中的 `AppRun` |

- **选架构**　Intel 和 AMD 的 64 位处理器选 x64、x86_64 或 amd64，Apple 芯片和其他 64 位 ARM 处理器选 arm64 或 aarch64。
- **Windows**　安装版创建开始菜单快捷方式，可在系统设置中卸载。便携版双击启动。ZIP 需完整解压，保留旁边的 DLL 和 `platforms` 文件夹。
- **macOS**　打开 PKG 安装，或将 ZIP 中的应用移入“应用程序”。单文件版下载后用 `chmod +x` 添加执行权限。CI 使用本地签名，未使用 Apple Developer ID 签名或公证，系统可能阻止打开。
- **Linux**　Debian / Ubuntu 系使用 `sudo apt install ./文件名.deb`，Fedora 系使用 `sudo dnf install ./文件名.rpm`。AppImage 添加执行权限后即可启动。没有 FUSE 时可以追加 `--appimage-extract-and-run`。也可完整解开 `.tar.xz` 后运行 `./SSH-Desk/AppRun`。
- Windows 和 macOS 的单文件版包含动态 Qt 库，启动时释放到独立临时目录，正常退出后清理。单文件版和安装版都使用当前用户的偏好设置和 SSH 配置。Linux 原生包使用系统 Qt，便携包包含 Qt。Linux 包在 Ubuntu 24.04 构建，较旧的系统可能缺少所需的运行库。

### 第一次配置主机

1. 点 **添加主机**，把主机别名改成自己要用的名称，例如 `build`。
2. 主机地址可以直接粘贴 `dev@server.example.org:2222`，点击 **拆分填写**。已有用户名或端口与粘贴值冲突时，可自行决定保留哪一个。
3. 需要指定密钥时，从 **登录密钥** 选择路径。需要跳板时，可从 **跳板机** 选择已有主机别名。
4. 点顶部 **检查**，选中问题后可 **定位到此行**。点 **保存** 才写入磁盘。**复制命令** 只复制文本。

### 离线检查与辅助填写

- **检查** 只读取当前编辑内容。不会建立 SSH 连接、查询 DNS、执行配置中的命令或展开 `Include`。它不能验证连通性、密钥有效性或其他版本客户端的行为。
- 端口、次数和八进制掩码会限制输入。下拉菜单显示“说明（原始值）”，例如“仅 IPv6（inet6）”，实际配置只写入 `inet6`。
- 端口转发、跳板机、超时与心跳间隔可以分项填写，预览会随输入更新。多级跳板、套接字路径或 `1h30m` 这类组合写法可以用 **直接输入**。
- 保存时检查改动行上的已知格式错误。重复选项、跳板指向自身、代理选项冲突等作为建议列出。已有文件中的未知扩展可以原样保留。

### 配置参数

- **主机配置 → 配置参数** 按文件顺序显示这一段所有已填参数。点 **配置参数** 展开可搜索的参数列表。收起后已填项仍在原处。上方常用字段与列表中第一条同名参数同步。
- **圆圈问号** 悬停显示参数用途。支持按参数名和说明文字搜索，例如输入“心跳”查找保活参数，输入“端口转发”查找转发选项。搜索时已填写的参数仍然可见。
- **添加参数** 可按名称、说明搜索并选择参数，也可直接输入新版或平台专属参数。参数值按 OpenSSH 单行语法填写，可包含多个参数、引号和占位符。
- 点击已填项可修改或删除这一条。右键可上移或下移。多个 `IdentityFile`、`LocalForward` 等分别显示。单条修改会保留行内注释和相邻配置。
- **登录密钥** 可选已有的 `IdentityFile` 路径或当前目录中的私钥，也可手动输入或清空。自动候选忽略 `.pub`，同名私钥存在时会列出私钥。只依据文件名筛选，不读取密钥内容。已有公钥引用原样保留，仍可手动指定。

### 全局 / Match 规则

- **全局配置** 对应首个 `Host` 或 `Match` 之前的设置。`Host *` 仍列在主机配置页。
- 选择 **添加 Match 规则**，先填主机名等条件，再点 **添加条件**。例如主机名填 `*.example.org`，登录用户填 `deploy,admin`，两行都满足时才会应用本段设置。勾选 **排除** 可反转这一行的条件。
- 每行右侧的垃圾桶只删除本条件。顶部的垃圾桶会先确认，再删除整条 Match 规则及其参数。
- 预览会实时更新。点 **直接输入** 可编辑 `Match` 后的内容。点 **分项填写** 可切回表单。未识别的扩展和超过 128 项的长规则保留为直接输入。`exec` 命令只作为文本编辑，实际运行 SSH 时请使用可信配置。

参数目录参考 [OpenSSH 客户端配置手册](https://man.openbsd.org/ssh_config.5)，另含部分平台扩展和旧名称。内置 117 项中英文说明。自定义参数没有内置说明时仍可编辑和保存。不同平台和版本支持的值可能不同。编辑和保存不会展开 `Include` 或执行 `Match exec`。

### 设置

点击左下角的 **设置 / Settings**。

- **主题** 可选浅色、深色或跟随系统（默认）。选择后即时预览。点 **应用** 保存，点 **取消**、右上角的关闭按钮或按 Esc 可撤销预览。系统能向 Qt 发送外观变化通知时，跟随系统模式会自动更新。使用 Qt 6.4 构建时，程序启动时读取系统配色。
- **界面语言** 默认跟随系统，中文系统显示简体中文，其他系统显示英文。可手动选择 **简体中文** 或 **English**，点击 **应用 / Apply** 即时切换。编辑内容和撤销记录会保留。Windows 原生选择器中的确认和取消按钮使用系统语言。
- **源文件** 可设置字号和行号显示。**默认视图** 在下次打开文件时生效。只有全局配置或注释的非空文件会直接显示源码。

**恢复默认** 后点 **应用** 即可重置这些偏好，已收藏的目录不受影响。设置保存在当前用户的应用偏好中，不修改 SSH 配置文件。

### 窗口和编辑器

自绘标题栏与文件名、保存状态合并。拖动顶部空白处移动窗口，双击可最大化或还原。拖动窗口边缘或四角调整大小。右上角提供最小化、最大化和关闭，关闭时仍会检查未保存的更改。

应用内的设置、远程连接、新建配置、确认和错误提示统一使用自绘标题栏，跟随应用主题和语言。拖动标题栏可移动弹窗。文件和文件夹选择器保留系统原生窗口。

- 新建配置时，输入无扩展名的文件名会自动补全 `.conf`，`config` 除外。同名文件可以直接打开，文件名不合法时可在原处修改。
- 删除主机、移除目录时，默认选中 **取消**。移除目录只从列表移除，磁盘文件保留。
- 有未保存的更改时，可以选择 **保存**、**不保存** 或 **取消**。按 Esc 或点击右上角的关闭按钮会取消当前操作，保留编辑内容。

浏览表单时按需载入源文件编辑器。修改主机字段只记录实际变化的文本范围，切换到“源文件”后仍可撤销或重做。源文件只对可见行做语法高亮。

### 在 Windows 里选择 WSL 目录

1. 点击左侧 **添加本地 / WSL 目录**，打开 Windows 系统文件夹选择器。
2. 在底部点 **Open WSL Folder**（打开 WSL 文件夹），选择 **Ubuntu-26.04** 或其他发行版。只有一个发行版时直接进入。也可使用资源管理器的 Linux 入口。
3. 逐层打开 `home`、你的 Linux 用户目录和 `.ssh`，点 **Select Folder**（选择文件夹）。确认与取消按钮采用 Windows 显示语言。如果目录还不存在，可在该发行版终端执行 `mkdir -p -m 700 ~/.ssh` 后再选择。
4. 左侧对应目录会标有 WSL。确认顶栏路径后编辑、保存。配置由该发行版的默认用户读写。

选择器支持 `\\wsl.localhost\Ubuntu-26.04\home\用户名\.ssh` 和 `\\wsl$\Ubuntu-26.04\home\用户名\.ssh`。发行版根目录是浏览入口，需选中属于当前 Linux 用户的目录。Windows 版通过 `wsl.exe` 在发行版里处理文件，无需在 WSL 中开启 SSH 服务。参见 [Microsoft 的 WSL 文件系统说明](https://learn.microsoft.com/windows/wsl/filesystems)。

### SSH 远程目录

点击左侧 **添加 SSH 远程目录**。选中已收藏的远程目录只会打开连接表单。点击 **连接并打开** 后才访问远程目录。新设置在成功连接后生效，连接失败时可以直接在表单内修改。

1. **SSH 配置文件** 留空沿用客户端默认配置，或点 **浏览** 选择已有的 OpenSSH 客户端配置文件。打开已保存的本机或 WSL 配置时，可以点 **使用当前文件** 引用磁盘上的版本，并带入当前选中的单个主机别名。指定文件等同于 [ssh -F](https://man.openbsd.org/ssh#F)，只选择自己信任的文件。配置中的命令可能在连接时执行。
2. **登录地址** 可以填 `dev@server.example.org`，也可以直接选配置中的 `Host` 别名。下拉列表显示所选文件里直接声明的简单别名，忽略通配符和重复项。通过 `Include` 引入的别名可手动输入。连接时由 OpenSSH 解析配置。
3. **端口** 留空会沿用 SSH 配置，未配置时通常为 22。手动输入 1–65535 的整数可覆盖配置。**远程目录** 指登录后要编辑的目录，可填 `~/.ssh`、`~/work/config.d` 或绝对路径。
4. **登录密钥** 可留空，也可从下拉列表选择私钥。可以手动输入或浏览指定 `.pub` 公钥。选择公钥时，需让 SSH 密钥代理（`ssh-agent`）持有相应私钥。有口令的私钥也请先用 `ssh-add` 加载。参见 [OpenSSH 的身份文件说明](https://man.openbsd.org/ssh#i)。指定身份文件后，连接会附加 `-i` 和 `IdentitiesOnly=yes`，配置文件中已有的 `IdentityFile` 条目仍然有效。
5. 点击 **连接并添加**。程序只记录配置文件和密钥的路径，后续连接会重新读取文件。启动时只打开本机目录。

Windows 上的两个 **浏览** 按钮也提供 **Open WSL Folder**。如果从 WSL 选择文件，工具会使用该发行版的 OpenSSH 客户端和对应的用户目录。配置文件和身份文件一起指定时，两者需都在 Windows，或都在同一个 WSL 发行版。连接前，请在对应环境中核对并信任服务器主机密钥，确认可以免交互登录。工具不保存密码或私钥，不自动接受未知主机密钥。

远端需要 Linux 或 macOS 的 `/bin/sh`、常见系统工具和 `sha256sum` 或 `shasum`。不要求安装 Python 或额外服务。不支持仅开放 SFTP、没有 POSIX shell 的服务器，也不支持需要交互输入密码或验证码的登录。每次远程操作单独建立连接。

### 文件与编辑规则

- 左侧列出选中目录当前层的 `config` 和常规命名的 `*.conf` 文件。允许中文、英文、数字、空格、下划线、点和短横线。空目录会显示待创建的 `config`。文件区的 **＋** 可新建其他配置。目录区的 **×** 只移除已收藏的目录。
- 每个目录独立编辑。添加目录不会擅自修改主配置。若希望 OpenSSH 使用多个配置片段，可在相应系统的主配置开头加入 `Include ~/.ssh/config.d/*.conf`。也可用 `ssh -F /path/to/config my-host` 指定独立配置。[OpenSSH 配置手册](https://man.openbsd.org/ssh_config) 解释了匹配和加载顺序。
- 新规则放在已有 `Host` 或 `Match` 前面。复制命令、跳转到源文件、删除规则位于表单右上角。删除整段会同时移除其中的所有参数。
- “源文件”可编辑整份文件。保存前检查已修改的配置行。请在目标环境中核对实际生效的配置。
- 支持 1 MiB 以内的 UTF-8 文件及常见 LF、CRLF 换行。混合行尾会统一。只处理当前用户拥有的普通文件和目录，不直接写入链接，也不提供系统级配置编辑或提权操作。
- 保存时先写入临时文件，比较原内容后替换。外部变更会阻止保存，编辑内容仍在窗口中。请先在“源文件”中复制自己的改动，重新载入后再合并。没有持久化版本历史。本机 Linux、macOS、WSL 及远程新写入的文件设置为 `0600`。Windows 本地文件使用当前用户目录权限。
- **快捷键**　Ctrl+S 保存，Ctrl+N 在当前页新建主机或 Match 规则，Ctrl+F 搜索主机或条件。macOS 对应使用 Command。表单切换到源文件后也可通过编辑器的撤销功能回退未保存的整段改动。

## 从源码构建

需要 CMake 3.21 以上、Qt 6.4 以上和 C++17 编译器。Qt 模块为 Widgets、Concurrent、Test，关闭测试可传 `-DBUILD_TESTING=OFF`。Windows 请在与 Qt 套件匹配的 MSVC 开发者终端运行。Linux 可通过发行版安装 `qt6-base-dev` 和 `qt6-qpa-plugins`。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="/path/to/Qt"
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
```

系统能直接找到 Qt 时可省去 `CMAKE_PREFIX_PATH`。Windows 测试前把 Qt 的 `bin` 加入 PATH。重新发布 Windows 版本可使用 [windeployqt](https://doc.qt.io/qt-6/windows-deployment.html)。使用 macOS 26 SDK 时建议选择 [Qt 6.10 或更新版本](https://doc.qt.io/qt-6.10/supported-platforms.html)。在 macOS 上执行 `sh scripts/macos.sh` 可构建并测试应用，脚本会调用 [macdeployqt](https://doc.qt.io/qt-6/macos-deployment.html)。在 Ubuntu 上安装 `dpkg-dev` 后，运行 `cd build && cpack -G DEB` 可生成安装包。

### 持续集成

推送到 `main` 或向它提交合并请求时，[CI](https://github.com/minelogy-dev/SSH-Desk/blob/main/.github/workflows/ci.yml) 会并行构建并测试 Windows、Ubuntu 和 macOS，测试通过后打包。也可以在 GitHub Actions 里选择 **Run workflow** 手动运行。Windows 使用 Qt 6.8.3，macOS 使用 Qt 6.10.3，Ubuntu 使用系统提供的 Qt 6。打包后会用 `--version` 检查应用能否加载 Qt 并退出，这一步不会打开配置文件。工作流不需要 SSH 密钥或远程服务器。

### 维护界面翻译

英文文案使用 `Desk::tr()`，简体中文译文在 `i18n/sshdesk_zh_CN.ts`。编译好的 `.qm` 已作为 Qt 资源随程序分发，常规构建无需安装 Qt Linguist。更新文字时，在项目根目录用 Qt 6 的工具执行以下步骤，在 Linguist 中保存译文后再运行最后一行，随后重新构建程序。

```sh
lupdate src -locations none -no-obsolete -source-language en -target-language zh_CN -ts i18n/sshdesk_zh_CN.ts
linguist i18n/sshdesk_zh_CN.ts
lrelease -compress i18n/sshdesk_zh_CN.ts
```

### 验证范围

常规测试使用隔离目录，覆盖 Match 条件的增删与切换、私钥筛选、主机增改、规则保留、路径解析、保存冲突、语言和主题切换、主题预览撤销、弹窗标题栏、偏好持久化和编辑撤销记录。可选集成测试在指定目录内创建随机命名的测试片段，请使用可丢弃的目录。WSL 和远程测试会保留这些片段以供核查。

| 可选环境变量 | 用途 |
| --- | --- |
| `SSH_DESK_WSL_TEST_DIR` | Windows 下选择的 WSL 临时目录，使用完整 UNC 路径 |
| `SSH_DESK_ALLOW_REMOTE_TEST` | 默认关闭远程测试。仅在明确设为 `1` 并指定远端测试目录后启用 |
| `SSH_DESK_REMOTE_TEST_DIR` | SSH 远端临时目录，使用绝对路径 |
| `SSH_DESK_TEST_HOST`、`SSH_DESK_TEST_PORT` | 远程测试的登录地址或别名、端口，端口为 0 时沿用配置 |
| `SSH_DESK_TEST_CONFIG`、`SSH_DESK_TEST_IDENTITY` | 可选的客户端配置文件和身份文件的绝对路径 |
| `SSH_DESK_SCREENSHOTS` | 已存在的截图输出目录，用于检查窗口布局 |

常规测试使用 `ssh -G -F` 离线解析固定样例，不会连接 SSH 服务器。WSL 原生文件选择器已在 Windows 11 和 Ubuntu-26.04 的临时目录中手动验证，CI 不操作本机 WSL 目录。

## 许可证

SSH Desk 采用 [MIT 许可证](LICENSE)。随包分发的第三方组件保留各自的许可证，详见 [Qt 及相关组件声明](https://github.com/minelogy-dev/SSH-Desk/tree/main/third_party/qt)。
