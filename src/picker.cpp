// SPDX-FileCopyrightText: 2026 minelogy-dev
// SPDX-License-Identifier: MIT

#include "picker.h"
#include "storage.h"
#include "prompts.h"
#include "preferences.h"

#include <QDir>
#include <QFileDialog>
#include <QSettings>
#include <QWidget>
#include <optional>

#ifdef Q_OS_WIN
#include <QWindow>
#include <memory>
#include <windows.h>
#include <shobjidl.h>
#include <shlobj.h>

namespace {
template <class T> struct ComPtr {
    T *p = nullptr;
    ~ComPtr() { if (p) p->Release(); }
    T *operator->() const { return p; }
};

class Apartment {
public:
    const HRESULT status = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ~Apartment() { if (SUCCEEDED(status)) CoUninitialize(); }
};

// Some Explorer configurations hide the Linux namespace from file pickers.
// Expose the installed distributions inside the native dialog as well.
class WslMenu final : public IFileDialogEvents, public IFileDialogControlEvents {
    static constexpr DWORD buttonId = 820;
    ULONG refs = 1;
    QStringList distros;
public:
    void install(IFileOpenDialog *dialog, DWORD *cookie)
    {
        QSettings registry("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Lxss",
                           QSettings::NativeFormat);
        for (const auto &key : registry.childGroups()) {
            const QString name = registry.value(key + "/DistributionName").toString();
            if (!name.isEmpty() && !name.contains('/') && !name.contains('\\')) distros << name;
        }
        ComPtr<IFileDialogCustomize> controls;
        if (distros.isEmpty() || FAILED(dialog->QueryInterface(IID_PPV_ARGS(&controls.p)))) return;
        if (FAILED(dialog->Advise(this, cookie))) return;
        distros.sort(Qt::CaseInsensitive);
        // The shell sizes custom push buttons to the text's exact width.
        // Allow the same horizontal breathing room as the built-in controls.
        const auto text = ("    " + Desk::tr("Open WSL Folder") + "    ").toStdWString();
        controls->AddPushButton(buttonId,text.c_str());
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void **out) override
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid == IID_IUnknown || iid == IID_IFileDialogEvents)
            *out = static_cast<IFileDialogEvents *>(this);
        else if (iid == IID_IFileDialogControlEvents)
            *out = static_cast<IFileDialogControlEvents *>(this);
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override
    {
        ULONG n = --refs;
        if (!n) delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE OnButtonClicked(IFileDialogCustomize *ui, DWORD id) override
    {
        if (id != buttonId || distros.isEmpty()) return S_OK;
        ComPtr<IFileOpenDialog> dialog;
        if (FAILED(ui->QueryInterface(IID_PPV_ARGS(&dialog.p)))) return S_OK;
        ComPtr<IOleWindow> shell;
        HWND owner = nullptr;
        if (SUCCEEDED(dialog->QueryInterface(IID_PPV_ARGS(&shell.p)))) shell->GetWindow(&owner);
        if (!owner) owner = GetActiveWindow();
        int index = 0;
        if (distros.size() > 1) {
            const auto menu = CreatePopupMenu();
            if (!menu) return E_FAIL;
            for (int i = 0; i < distros.size(); ++i) {
                auto name = distros.at(i);
                name.replace("&","&&");
                AppendMenuW(menu, MF_STRING, UINT_PTR(i + 1), name.toStdWString().c_str());
            }
            // Anchor to the control for both mouse and keyboard activation.
            POINT point{};
            RECT bounds{};
            HWND button = GetFocus();
            if (button && IsChild(owner, button) && GetWindowRect(button,&bounds))
                point = {bounds.left,bounds.bottom};
            else
                GetCursorPos(&point);
            const UINT selected = TrackPopupMenuEx(menu, TPM_LEFTALIGN | TPM_RETURNCMD | TPM_NONOTIFY,
                                                   point.x, point.y, owner, nullptr);
            DestroyMenu(menu);
            if (!selected || selected > distros.size()) return S_OK;
            index = int(selected) - 1;
        }
        const auto name = distros.at(index);
        for (const QString &host : {"wsl.localhost", "wsl$"}) {
            const auto unc = ("\\\\" + host + "\\" + name + "\\").toStdWString();
            ComPtr<IShellItem> folder;
            if (SUCCEEDED(SHCreateItemFromParsingName(unc.c_str(), nullptr, IID_PPV_ARGS(&folder.p))) &&
                SUCCEEDED(dialog->SetFolder(folder.p))) return S_OK;
        }
        // The shell owns this modal, not Qt. Keep the warning above it and
        // restore focus to the original picker without replacing its controls.
        std::unique_ptr<QWindow> picker(owner ? QWindow::fromWinId(WId(owner)) : nullptr);
        const bool enabled = owner && IsWindowEnabled(owner);
        if (enabled) EnableWindow(owner,FALSE);
        Prompts::warning(nullptr,Desk::tr("Open WSL Folder"),
                         Desk::tr("Could not open this distribution. Check that it can start."),picker.get());
        if (enabled && IsWindow(owner)) {
            EnableWindow(owner,TRUE);
            SetActiveWindow(owner);
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnItemSelected(IFileDialogCustomize *, DWORD, DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnCheckButtonToggled(IFileDialogCustomize *, DWORD, BOOL) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnControlActivating(IFileDialogCustomize *, DWORD) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnFileOk(IFileDialog *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnFolderChanging(IFileDialog *, IShellItem *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnFolderChange(IFileDialog *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnSelectionChange(IFileDialog *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnTypeChange(IFileDialog *) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnOverwrite(IFileDialog *, IShellItem *, FDE_OVERWRITE_RESPONSE *p) override
    { *p = FDEOR_DEFAULT; return S_OK; }
    HRESULT STDMETHODCALLTYPE OnShareViolation(IFileDialog *, IShellItem *, FDE_SHAREVIOLATION_RESPONSE *p) override
    { *p = FDESVR_DEFAULT; return S_OK; }
};

QString windowsPicker(QWidget *parent, const QString &start, bool &handled,
                      std::optional<ClientFile> type = {})
{
    Apartment sta;
    ComPtr<IFileOpenDialog> dialog;
    if (FAILED(sta.status) || FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr,
            CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog.p)))) return {};
    FILEOPENDIALOGOPTIONS flags = 0;
    if (FAILED(dialog->GetOptions(&flags)) ||
        FAILED(dialog->SetOptions(flags | (type ? FOS_FILEMUSTEXIST : FOS_PICKFOLDERS) | FOS_FORCEFILESYSTEM |
                    FOS_PATHMUSTEXIST | FOS_FORCESHOWHIDDEN | FOS_NOCHANGEDIR | FOS_DONTADDTORECENT))) return {};
    // Leave Open, Select Folder and Cancel to the shell so they use its language.
    const auto title = (!type ? Desk::tr("Select SSH Configuration Folder")
                        : *type == ClientFile::Config ? Desk::tr("Select SSH Configuration File")
                                                    : Desk::tr("Select a private or public key")).toStdWString();
    dialog->SetTitle(title.c_str());
    if (type) {
        const auto all = Desk::tr("All files").toStdWString();
        const auto configs = Desk::tr("SSH configuration").toStdWString();
        const auto pub = Desk::tr("Public keys").toStdWString();
        const auto keys = Desk::tr("Key files").toStdWString();
        const COMDLG_FILTERSPEC files{all.c_str(), L"*"};
        if (*type == ClientFile::Config) {
            const COMDLG_FILTERSPEC filters[] = {files,{configs.c_str(), L"config;*.conf;ssh_config"}};
            dialog->SetFileTypes(2,filters);
        } else {
            const COMDLG_FILTERSPEC filters[] = {files,{pub.c_str(), L"*.pub"},
                                                {keys.c_str(), L"id_*;*.pem;*.key"}};
            dialog->SetFileTypes(3,filters);
        }
    }
    // The shell's Linux namespace enumerates the distributions on demand. Do
    // not launch every WSL instance when a local folder is being selected.
    ComPtr<IShellItem> linuxItem;
    if (SUCCEEDED(SHCreateItemFromParsingName(L"::{B2B4A4D1-2754-4140-A2EB-9A76D9D7CDC6}",
                                             nullptr, IID_PPV_ARGS(&linuxItem.p))))
        dialog->AddPlace(linuxItem.p, FDAP_TOP);
    if (!start.isEmpty()) {
        ComPtr<IShellItem> folder;
        const auto dir = QDir::toNativeSeparators(start).toStdWString();
        if (SUCCEEDED(SHCreateItemFromParsingName(dir.c_str(), nullptr, IID_PPV_ARGS(&folder.p))))
            dialog->SetFolder(folder.p);
    }
    DWORD cookie = 0;
    ComPtr<WslMenu> menu;
    menu.p = new WslMenu;
    menu->install(dialog.p, &cookie);
    const HRESULT shown = dialog->Show(parent ? reinterpret_cast<HWND>(parent->winId()) : nullptr);
    if (cookie) dialog->Unadvise(cookie);
    if (shown == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        handled = true;
        return {};
    }
    ComPtr<IShellItem> chosen;
    if (FAILED(shown) || FAILED(dialog->GetResult(&chosen.p))) return {};
    PWSTR path = nullptr;
    if (FAILED(chosen->GetDisplayName(SIGDN_FILESYSPATH, &path))) return {};
    const auto result = QString::fromWCharArray(path);
    CoTaskMemFree(path);
    handled = true;
    return result; // Keep the two leading UNC separators verbatim.
}
}
#endif

QString pickDirectory(QWidget *parent, const QString &start)
{
#ifdef Q_OS_WIN
    bool handled = false;
    const auto path = windowsPicker(parent, start, handled);
    if (handled) return path;
#endif
    QFileDialog dialog(parent, Desk::tr("Select SSH Configuration Folder"), start.isEmpty() ? QDir::homePath() : start);
    dialog.setFileMode(QFileDialog::Directory);
    dialog.setOption(QFileDialog::ShowDirsOnly);
    dialog.setOption(QFileDialog::DontResolveSymlinks);
    dialog.setFilter(QDir::AllDirs | QDir::Hidden | QDir::NoDotAndDotDot);
    if (dialog.exec() != QDialog::Accepted) return {};
    return dialog.selectedFiles().value(0);
}

QString pickClientFile(QWidget *parent, const QString &start, ClientFile type)
{
#ifdef Q_OS_WIN
    bool handled = false;
    const auto path = windowsPicker(parent, start, handled, type);
    if (handled) return path;
#endif
    const bool config = type == ClientFile::Config;
    return QFileDialog::getOpenFileName(parent,
        config ? Desk::tr("Select SSH Configuration File") : Desk::tr("Select a private or public key"),start,
        config ? Desk::tr("All files (*);;SSH configuration (config *.conf ssh_config)") :
                 Desk::tr("All files (*);;Public keys (*.pub);;Key files (id_* *.pem *.key)"),
        nullptr,QFileDialog::DontResolveSymlinks);
}

QString pickIdentity(QWidget *parent, const Location &folder)
{
    if (folder.type == Location::Remote) return {};
    const auto file = pickClientFile(parent,folder.displayPath(),ClientFile::Identity);
    if (file.isEmpty()) return {};
    const auto selected = Location::local(file);
    if (selected.type != folder.type || selected.endpoint.compare(folder.endpoint,Qt::CaseInsensitive)) {
        Prompts::warning(parent,Desk::tr("SSH key"),
                         Desk::tr("Use a config and key from the same system or WSL distribution."));
        return {};
    }
    return selected.path;
}
