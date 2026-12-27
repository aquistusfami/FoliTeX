#include "windowsupdate.h"

#include <QAction>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDialog>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSslSocket>
#include <QSet>
#include <QSysInfo>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QUuid>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <QVersionNumber>
#include <archive.h>
#include <archive_entry.h>
#include <qt_windows.h>
#include <aclapi.h>
#include <bcrypt.h>
#include <sddl.h>
#include <memory>

namespace WindowsUpdate
{
namespace
{
const QString repository = "aquistusfami/FoliTeX";
const QString marker = "folitex-portable-files.txt";
const QString helper = "folitex-updater.exe";
constexpr qint64 archiveLimit = 256 * 1024 * 1024;
const QByteArray updateKey = FOLITEX_UPDATE_KEY; // P-256 public key, X then Y; empty: no updates

bool plainPath(const QString &path)
{
    static const QRegularExpression safe(R"(^[\p{L}\p{N}_.+ ()\-]+$)", QRegularExpression::UseUnicodePropertiesOption);
    static const QRegularExpression device(R"(^(CON|PRN|AUX|NUL|COM[0-9¹²³]|LPT[0-9¹²³])(?:\.|$))",
                                           QRegularExpression::CaseInsensitiveOption);
    for (const auto &part : path.split('/'))
        if (!safe.match(part).hasMatch() || part.endsWith('.') || part.endsWith(' ') || device.match(part).hasMatch())
            return false;
    return true;
}

bool regularTree(const QString &path)
{
    QFile inventory(path + '/' + marker);
    if (!inventory.open(QIODevice::ReadOnly) || inventory.size() > 2 * 1024 * 1024) return false;
    if (inventory.readLine().trimmed() != "FoliTeX Windows portable 1") return false;
    QSet<QString> expected{marker};
    while (!inventory.atEnd())
    {
        const QString entry = QString::fromUtf8(inventory.readLine()).trimmed();
        if (!plainPath(entry) || expected.contains(entry)) return false;
        expected.insert(entry);
    }
    if (!expected.contains("folitex.exe") || !expected.contains(helper)) return false;
    QSet<QString> expectedDirectories;
    for (QString entry : expected)
        while (entry.contains('/'))
        {
            entry.truncate(entry.lastIndexOf('/'));
            expectedDirectories.insert(entry);
        }
    QSet<QString> present;
    QDirIterator files(path, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (files.hasNext())
    {
        const QString file = files.next();
        const DWORD attributes = GetFileAttributesW(QDir::toNativeSeparators(file).toStdWString().c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        const auto relative = QDir(path).relativeFilePath(file);
        if (attributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            if (!expectedDirectories.contains(relative)) return false;
        }
        else present.insert(relative);
    }
    return present == expected;
}

QString unpack(const QString &file, const QString &destination)
{
    std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), archive_read_free);
    if (!reader) return "Could not allocate ZIP reader.";
    archive_read_support_format_zip(reader.get());
    if (archive_read_open_filename_w(reader.get(), file.toStdWString().c_str(), 65536) != ARCHIVE_OK)
        return "Could not open update ZIP.";
    QSet<QString> seen;
    qint64 total = 0;
    archive_entry *entry = nullptr;
    int status = 0;
    while ((status = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK)
    {
        const auto *raw = archive_entry_pathname_utf8(entry);
        const auto type = archive_entry_filetype(entry);
        QString name = QString::fromUtf8(raw);
        if (type == AE_IFDIR && name.endsWith('/')) name.chop(1);
        const QString key = name.toCaseFolded();
        if (seen.size() >= 20000 || seen.contains(key) || !plainPath(name)
            || (name != "FoliTeX" && !name.startsWith("FoliTeX/")) || archive_entry_symlink(entry)
            || archive_entry_hardlink(entry) || archive_entry_is_encrypted(entry))
            return "The update ZIP contains unsafe entries.";
        seen.insert(key);
        const QString outputPath = destination + '/' + name;
        if (type == AE_IFDIR)
        {
            if (!QDir().mkpath(outputPath)) return "Could not create update directory.";
            continue;
        }
        if (type != AE_IFREG || !QDir().mkpath(QFileInfo(outputPath).absolutePath()))
            return "The update ZIP contains an unsupported entry.";
        QFile output(outputPath);
        if (!output.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return "Could not stage update file.";
        char buffer[65536];
        qint64 n;
        while ((n = archive_read_data(reader.get(), buffer, sizeof buffer)) > 0)
        {
            total += n;
            if (total > 1024LL * 1024 * 1024 || output.write(buffer, n) != n) return "Could not extract update files.";
        }
        if (n < 0 || !output.flush()) return "Could not extract update files.";
    }
    if (status != ARCHIVE_EOF || !regularTree(destination + "/FoliTeX")) return "The update package is incomplete.";
    return {};
}

class StagingDirectory
{
public:
    explicit StagingDirectory(const QString &parent)
    {
        QDir directory(parent);
        const auto volume = QDir::toNativeSeparators(directory.absolutePath().left(3)).toStdWString();
        DWORD flags = 0;
        if (!GetVolumeInformationW(volume.c_str(), nullptr, 0, nullptr, nullptr, &flags, nullptr, 0)
            || !(flags & FILE_PERSISTENT_ACLS)) return;

        // Pin from the volume root down so each pathname component stays stable.
        QStringList ancestors;
        do { ancestors.prepend(directory.absolutePath()); } while (directory.cdUp());
        for (const auto &ancestor : ancestors)
        {
            const DWORD access = FILE_READ_ATTRIBUTES | (ancestor == ancestors.last() ? READ_CONTROL : 0);
            HANDLE handle = openDirectory(ancestor, access);
            if (handle == INVALID_HANDLE_VALUE) return;
            m_ancestors.append(handle);
        }

        HANDLE token = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return;
        DWORD length = 0;
        GetTokenInformation(token, TokenUser, nullptr, 0, &length);
        QByteArray user(qsizetype(length), Qt::Uninitialized);
        const bool gotUser = length && GetTokenInformation(token, TokenUser, user.data(), length, &length);
        CloseHandle(token);
        if (!gotUser) return;
        const PSID sid = reinterpret_cast<TOKEN_USER *>(user.data())->User.Sid;
        if (!trustedParent(m_ancestors.last(), sid)) return;
        LPWSTR sidText = nullptr;
        if (!ConvertSidToStringSidW(sid, &sidText)) return;
        const auto sddl = QString("O:%1D:P(A;OICI;FA;;;%1)(A;OICI;FA;;;SY)").arg(QString::fromWCharArray(sidText)).toStdWString();
        LocalFree(sidText);

        PSECURITY_DESCRIPTOR requested = nullptr;
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &requested, nullptr)) return;
        const QString path = QDir(parent).filePath(".folitex-update-" + QUuid::createUuid().toString(QUuid::WithoutBraces));
        const auto native = QDir::toNativeSeparators(path).toStdWString();
        SECURITY_ATTRIBUTES security{sizeof(security), requested, FALSE};
        if (CreateDirectoryW(native.c_str(), &security))
        {
            HANDLE candidate = openDirectory(path, FILE_READ_ATTRIBUTES | READ_CONTROL);
            if (candidate != INVALID_HANDLE_VALUE)
            {
                PSID actualOwner = nullptr;
                PACL actualAcl = nullptr, expectedAcl = nullptr;
                PSECURITY_DESCRIPTOR actual = nullptr;
                SECURITY_DESCRIPTOR_CONTROL control{};
                DWORD revision = 0;
                BOOL present = FALSE, defaulted = FALSE;
                const bool secured =
                    GetSecurityInfo(candidate, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
                                    &actualOwner, nullptr, &actualAcl, nullptr, &actual) == ERROR_SUCCESS
                    && actualOwner && EqualSid(sid, actualOwner)
                    && GetSecurityDescriptorControl(actual, &control, &revision) && (control & SE_DACL_PROTECTED)
                    && GetSecurityDescriptorDacl(requested, &present, &expectedAcl, &defaulted)
                    && present && sameAcl(actualAcl, expectedAcl);
                if (actual) LocalFree(actual);
                if (secured) { m_path = path; m_pin = candidate; }
                else CloseHandle(candidate);
            }
        }
        LocalFree(requested);
    }

    ~StagingDirectory()
    {
        if (isValid())
        {
            if (m_autoRemove)
            {
                // Remove children while the directory itself is pinned. After closing
                // the pin, only an empty directory at this unique name can be removed.
                const QFileInfoList children = QDir(m_path).entryInfoList(
                    QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
                for (const auto &child : children)
                {
                    if (child.isDir() && !child.isSymLink()) QDir(child.absoluteFilePath()).removeRecursively();
                    else QFile::remove(child.absoluteFilePath());
                }
            }
            CloseHandle(m_pin);
            if (m_autoRemove) RemoveDirectoryW(QDir::toNativeSeparators(m_path).toStdWString().c_str());
        }
        for (HANDLE handle : m_ancestors) CloseHandle(handle);
    }

    bool isValid() const { return m_pin != INVALID_HANDLE_VALUE; }
    QString path() const { return m_path; }
    QString filePath(const QString &name) const { return QDir(m_path).filePath(name); }
    void setAutoRemove(bool value) { m_autoRemove = value; }
    QList<HANDLE> pins() const
    {
        auto handles = m_ancestors;
        handles.append(m_pin);
        return handles;
    }

private:
    QString m_path;
    QList<HANDLE> m_ancestors;
    HANDLE m_pin = INVALID_HANDLE_VALUE;
    bool m_autoRemove = true;

    static bool trustedParent(HANDLE directory, PSID user)
    {
        alignas(DWORD) BYTE system[SECURITY_MAX_SID_SIZE], admins[SECURITY_MAX_SID_SIZE];
        DWORD systemSize = sizeof(system), adminsSize = sizeof(admins);
        if (!CreateWellKnownSid(WinLocalSystemSid, nullptr, system, &systemSize)
            || !CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, admins, &adminsSize)) return false;
        const auto trusted = [&](PSID sid)
        {
            return sid && IsValidSid(sid) && (EqualSid(sid, user) || EqualSid(sid, system) || EqualSid(sid, admins));
        };

        PSID owner = nullptr;
        PACL acl = nullptr;
        PSECURITY_DESCRIPTOR raw = nullptr;
        const DWORD status = GetSecurityInfo(directory, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION,
                                             &owner, nullptr, &acl, nullptr, &raw);
        const std::unique_ptr<void, decltype(&LocalFree)> descriptor(raw, LocalFree);
        if (status != ERROR_SUCCESS || !trusted(owner) || !acl || !IsValidAcl(acl)) return false;

        constexpr DWORD writes = FILE_ADD_FILE | FILE_ADD_SUBDIRECTORY | FILE_DELETE_CHILD | FILE_WRITE_ATTRIBUTES
                                 | FILE_WRITE_EA | DELETE | WRITE_DAC | WRITE_OWNER | GENERIC_WRITE | GENERIC_ALL;
        for (DWORD i = 0; i < acl->AceCount; ++i)
        {
            void *entry = nullptr;
            if (!GetAce(acl, i, &entry)) return false;
            const auto *header = static_cast<const ACE_HEADER *>(entry);
            if (header->AceFlags & INHERIT_ONLY_ACE) continue;
            if (header->AceType == ACCESS_DENIED_ACE_TYPE || header->AceType == ACCESS_DENIED_OBJECT_ACE_TYPE
                || header->AceType == ACCESS_DENIED_CALLBACK_ACE_TYPE || header->AceType == ACCESS_DENIED_CALLBACK_OBJECT_ACE_TYPE)
                continue;
            if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) return false;
            auto *allow = static_cast<ACCESS_ALLOWED_ACE *>(entry);
            if ((allow->Mask & writes) && !trusted(&allow->SidStart)) return false;
        }
        return true;
    }
    static bool sameAcl(PACL actual, PACL expected)
    {
        if (!actual || !expected || actual->AceCount != expected->AceCount) return false;
        for (DWORD i = 0; i < expected->AceCount; ++i)
        {
            void *actualEntry = nullptr, *expectedEntry = nullptr;
            if (!GetAce(actual, i, &actualEntry) || !GetAce(expected, i, &expectedEntry)) return false;
            const auto actualSize = static_cast<ACE_HEADER *>(actualEntry)->AceSize;
            const auto expectedSize = static_cast<ACE_HEADER *>(expectedEntry)->AceSize;
            if (actualSize != expectedSize || memcmp(actualEntry, expectedEntry, expectedSize)) return false;
        }
        return true;
    }
    static HANDLE openDirectory(const QString &path, DWORD access)
    {
        const auto native = QDir::toNativeSeparators(path).toStdWString();
        HANDLE handle = CreateFileW(native.c_str(), access | FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (handle == INVALID_HANDLE_VALUE) return handle;
        FILE_ATTRIBUTE_TAG_INFO info{};
        if (GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &info, sizeof(info))
            && (info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
            return handle;
        CloseHandle(handle);
        return INVALID_HANDLE_VALUE;
    }
};

bool startApply(const QString &program, const QString &installation, const StagingDirectory &staging)
{
    HANDLE owner = nullptr;
    if (!DuplicateHandle(GetCurrentProcess(), GetCurrentProcess(), GetCurrentProcess(), &owner,
                         SYNCHRONIZE, TRUE, 0)) return false;
    QList<HANDLE> handles{owner};
    for (HANDLE pin : staging.pins())
    {
        HANDLE inherited = nullptr;
        if (!DuplicateHandle(GetCurrentProcess(), pin, GetCurrentProcess(), &inherited, 0, TRUE, DUPLICATE_SAME_ACCESS))
        {
            for (HANDLE handle : handles) CloseHandle(handle);
            return false;
        }
        handles.append(inherited);
    }
    SIZE_T size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
    QByteArray bytes(qsizetype(size), Qt::Uninitialized);
    auto attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes.data());
    const bool initialized = size && InitializeProcThreadAttributeList(attributes, 1, 0, &size);
    bool ok = false;
    if (initialized && UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                                                handles.data(), size_t(handles.size()) * sizeof(HANDLE), nullptr, nullptr))
    {
        STARTUPINFOEXW startup{};
        startup.StartupInfo.cb = sizeof(startup);
        startup.lpAttributeList = attributes;
        PROCESS_INFORMATION process{};
        auto args = QString("\"%1\" %2 %3 \"%4\" \"%5\"")
                        .arg(program).arg(quintptr(owner)).arg(quintptr(handles.last())).arg(installation, staging.path()).toStdWString();
        const auto cwd = QDir::toNativeSeparators(QFileInfo(staging.path()).absolutePath()).toStdWString();
        ok = CreateProcessW(program.toStdWString().c_str(), args.data(), nullptr, nullptr, TRUE,
                            EXTENDED_STARTUPINFO_PRESENT, nullptr, cwd.c_str(), &startup.StartupInfo, &process);
        if (ok) { CloseHandle(process.hThread); CloseHandle(process.hProcess); }
    }
    if (initialized) DeleteProcThreadAttributeList(attributes);
    for (HANDLE handle : handles) CloseHandle(handle);
    return ok;
}

class Controller : public QObject
{
public:
    Controller(QMainWindow &window, QMenu &helpMenu, QString installation, std::function<void(const QString &)> notify)
        : QObject(&window), m_window(window), m_installation(std::move(installation)), m_notify(std::move(notify))
    {
        m_action = helpMenu.addAction("Check for updates…");
        connect(m_action, &QAction::triggered, this, [this] { open(); if (!m_reply && !m_staging && !m_release.size) check(); });
        auto *automatic = helpMenu.addAction("Check for updates daily");
        automatic->setCheckable(true);
        automatic->setChecked(QSettings().value("updates/daily", true).toBool());
        connect(automatic, &QAction::toggled, this, [](bool on) { QSettings().setValue("updates/daily", on); });
        QTimer::singleShot(1500, this, [this, automatic]
        {
            const auto last = QSettings().value("updates/checked").toDateTime();
            const auto now = QDateTime::currentDateTimeUtc();
            if (automatic->isChecked() && !m_reply && !m_staging && !(last.isValid() && last <= now && last.secsTo(now) < 24 * 3600))
                check();
        });
        // Late enough for the helper that installed this version to have finished.
        QTimer::singleShot(60 * 1000, this, [parent = QFileInfo(m_installation).absolutePath()]
        {
            auto *task = QThread::create([parent] { removeOldUpdates(parent); });
            connect(task, &QThread::finished, task, &QObject::deleteLater);
            task->start(QThread::LowPriority);
        });
    }

private:
    QMainWindow &m_window;
    QString m_installation;
    std::function<void(const QString &)> m_notify;
    QAction *m_action = nullptr;
    QDialog *m_dialog = nullptr;
    QLabel *m_label = nullptr;
    QPushButton *m_button = nullptr;
    QNetworkAccessManager m_network;
    QNetworkReply *m_reply = nullptr;
    Release m_release;
    QByteArray m_metadata;
    std::shared_ptr<StagingDirectory> m_staging;
    QFile m_download;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    qint64 m_received = 0;
    int m_redirects = 0;
    bool m_ready = false;
    QString m_status;
    QByteArray m_signature;
    static constexpr auto changedFolder = "The FoliTeX folder contains changed or extra files, which an update would remove. Move them out, or extract the new version into another folder.";

    void open()
    {
        if (!m_dialog)
        {
            m_dialog = new QDialog(&m_window);
            m_dialog->setWindowTitle("FoliTeX update");
            auto *layout = new QVBoxLayout(m_dialog);
            m_label = new QLabel(m_dialog);
            m_label->setWordWrap(true);
            m_label->setFixedWidth(m_label->fontMetrics().averageCharWidth() * 64);
            layout->addWidget(m_label);
            m_button = new QPushButton(m_dialog);
            layout->addWidget(m_button);
            connect(m_button, &QPushButton::clicked, this, [this]
            {
                if (m_ready) apply();
                else if (m_reply && m_staging) m_reply->abort();
                else if (!m_reply && !m_staging && m_release.size) download();
                else if (!m_reply && !m_staging) check();
            });
        }
        m_dialog->show();
        refresh();
    }

    void refresh()
    {
        if (!m_dialog) return;
        m_label->setText(m_status);
        m_button->setText(m_ready ? "Restart to update" : m_reply && m_staging ? "Cancel download" :
                          m_release.size ? "Update" : "Check for updates");
        m_button->setEnabled(m_ready || (m_reply && m_staging) || (!m_reply && !m_staging));
        m_label->setMinimumHeight(m_label->heightForWidth(m_label->width()));
        m_dialog->adjustSize();
    }

    void showStatus(const QString &status)
    {
        m_status = status;
        refresh();
    }

    QNetworkReply *get(const QUrl &url)
    {
        QNetworkRequest request(url);
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
        request.setTransferTimeout(30000);
        request.setRawHeader("User-Agent", "FoliTeX-Windows-Portable");
        auto *reply = m_network.get(request);
        reply->setReadBufferSize(256 * 1024);
        m_reply = reply;
        return reply;
    }

    void check()
    {
        m_release = {};
        m_metadata.clear();
        auto *reply = get(QUrl("https://api.github.com/repos/" + repository + "/releases/latest"));
        showStatus("Checking for updates…");
        auto receive = [this, reply]
        {
            m_metadata += reply->readAll();
            if (m_metadata.size() > 1024 * 1024) reply->abort();
        };
        connect(reply, &QNetworkReply::readyRead, this, receive);
        connect(reply, &QNetworkReply::finished, this, [this, reply, receive]
        {
            m_reply = nullptr;
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError ||
                reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
            {
                showStatus("Could not check GitHub Releases. Try again later.");
                return;
            }
            receive();
            QSettings().setValue("updates/checked", QDateTime::currentDateTimeUtc());
            if (m_metadata.size() <= 1024 * 1024)
                m_release = parseRelease(m_metadata, QCoreApplication::applicationVersion());
            showStatus(m_release.size ? "FoliTeX " + m_release.version + " is available." : "No compatible update available.");
            m_action->setText(m_release.size ? "Update to FoliTeX " + m_release.version + "…" : "Check for updates…");
            if (m_release.size && !(m_dialog && m_dialog->isVisible()))
                m_notify("FoliTeX " + m_release.version + " is available. Help → Update installs it.");
        });
    }

    void failed(const QString &status)
    {
        m_download.close();
        m_staging.reset();
        showStatus(status);
    }

    void download()
    {
        if (!regularTree(m_installation)) { showStatus(changedFolder); return; }
        m_staging = std::make_shared<StagingDirectory>(QFileInfo(m_installation).absolutePath());
        if (!m_staging->isValid()) { failed("FoliTeX cannot update itself here, because other accounts could change files in the folder that contains it. Move the FoliTeX folder into your user folder and try again."); return; }
        m_download.setFileName(m_staging->filePath("update.zip"));
        if (!m_download.open(QIODevice::WriteOnly)) { failed("Could not create update ZIP."); return; }
        m_received = 0;
        m_redirects = 0;
        m_hash.reset();
        m_signature.clear();
        downloadFrom(m_release.signatureUrl);
    }

    void downloadFrom(const QUrl &url)
    {
        const bool signature = m_signature.isEmpty(); // the signature comes first, then the package
        auto *reply = get(url);
        if (signature) showStatus("Checking the update's signature…");
        auto receive = [this, reply, signature]
        {
            const auto bytes = reply->readAll();
            if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) return;
            if (signature)
            {
                m_metadata += bytes;
                if (m_metadata.size() > 1024) reply->abort();
                return;
            }
            m_received += bytes.size();
            if (m_received > m_release.size || m_download.write(bytes) != bytes.size()) { reply->abort(); return; }
            m_hash.addData(bytes);
            showStatus(QString("Downloading update… %1 of %2 MB").arg(m_received / 1000000).arg(m_release.size / 1000000));
        };
        if (signature) m_metadata.clear();
        connect(reply, &QNetworkReply::readyRead, this, receive);
        connect(reply, &QNetworkReply::finished, this, [this, reply, receive, signature]
        {
            m_reply = nullptr;
            reply->deleteLater();
            const auto target = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
            if (!target.isEmpty())
            {
                const auto next = reply->url().resolved(target);
                if (++m_redirects <= 5 && downloadLocationAllowed(next)) downloadFrom(next);
                else failed("GitHub redirected the update to an unexpected location.");
                return;
            }
            if (reply->error() != QNetworkReply::NoError || reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
            {
                failed("Update download stopped. You can try again.");
                return;
            }
            receive();
            if (signature)
            {
                m_signature = m_metadata.trimmed();
                if (!signatureValid(m_release, m_signature, updateKey))
                {
                    failed("The update is not signed by the FoliTeX maintainer. It was not downloaded.");
                    return;
                }
                m_redirects = 0;
                downloadFrom(m_release.url);
                return;
            }
            if (m_received != m_release.size || m_hash.result().toHex() != m_release.sha256 || !m_download.flush())
            {
                failed("The download does not match the signed update.");
                return;
            }
            m_download.close();
            const auto archive = m_download.fileName(), staging = m_staging->path();
            showStatus("Preparing update…");
            auto result = std::make_shared<QString>();
            auto *task = QThread::create([archive, staging, result, owner = m_staging] { *result = stagePackage(archive, staging); });
            connect(task, &QThread::finished, task, &QObject::deleteLater);
            connect(task, &QThread::finished, this, [this, result]
            {
                if (!result->isEmpty()) { failed(*result); return; }
                QFile::remove(m_download.fileName());
                m_ready = true;
                showStatus("Update ready. Restart FoliTeX to install it.");
            });
            task->start();
        });
    }

    void apply()
    {
        if (!regularTree(m_installation))
        {
            showStatus(changedFolder);
            return;
        }
        const QString copiedHelper = m_staging->filePath(helper);
        if (!QFileInfo::exists(copiedHelper) && !QFile::copy(m_installation + '/' + helper, copiedHelper))
        {
            showStatus("Could not prepare the update helper.");
            return;
        }
        if (!m_window.close()) return;
        if (startApply(copiedHelper, m_installation, *m_staging))
        {
            m_staging->setAutoRemove(false);
            QCoreApplication::quit();
        }
        else
        {
            m_window.show();
            open();
            showStatus("Could not start the update helper. Your existing installation is intact.");
        }
    }
};
}

bool downloadLocationAllowed(const QUrl &url)
{
    if (!url.isValid() || url.scheme() != "https" || !url.userInfo().isEmpty() ||
        url.hasFragment() || url.port(443) != 443) return false;
    return url.host() == "release-assets.githubusercontent.com" ||
           (url.host() == "github.com" && url.path().startsWith('/' + repository + "/releases/download/"));
}

Release parseRelease(const QByteArray &json, const QString &currentVersion)
{
    static const QRegularExpression stable(R"(^v(0|[1-9][0-9]{0,7})\.(0|[1-9][0-9]{0,7})\.(0|[1-9][0-9]{0,7})$)");
    static const QRegularExpression digest(R"(^sha256:([0-9a-f]{64})$)");
    const auto object = QJsonDocument::fromJson(json).object();
    const QString tag = object["tag_name"].toString();
    if (!stable.match(tag).hasMatch() || object["draft"].toBool() || object["prerelease"].toBool()) return {};
    const QString version = tag.mid(1);
    if (QVersionNumber::fromString(version) <= QVersionNumber::fromString(currentVersion)) return {};
    const QString name = "FoliTeX-" + version + "-windows-x64.zip";
    const QUrl expected("https://github.com/" + repository + "/releases/download/" + tag + '/' + name);
    Release result;
    bool isSigned = false;
    for (const auto &value : object["assets"].toArray())
    {
        const auto asset = value.toObject();
        if (asset["name"].toString() == name + ".sig")
            isSigned = asset["browser_download_url"].toString() == expected.toString() + ".sig";
        if (asset["name"].toString() != name) continue;
        const auto hash = digest.match(asset["digest"].toString());
        const qint64 size = asset["size"].toInteger();
        if (!result.url.isEmpty() || asset["browser_download_url"].toString() != expected.toString() ||
            !hash.hasMatch() || size <= 0 || size > archiveLimit) return {};
        result = {expected, QUrl(expected.toString() + ".sig"), version, hash.captured(1).toLatin1(), size};
    }
    if (!isSigned) return {};
    return result;
}

bool signatureValid(const Release &release, const QByteArray &signature, const QByteArray &publicKey)
{
    static const QRegularExpression hex("^[0-9a-f]{128}$");
    if (!hex.match(signature).hasMatch() || !hex.match(publicKey).hasMatch()) return false;
    // The version is signed too, so an old signed package cannot be offered as a new one.
    const auto message = "FoliTeX update 1\n" + release.version.toLatin1() + '\n' + release.sha256 + '\n';
    auto digest = QCryptographicHash::hash(message, QCryptographicHash::Sha256);
    auto raw = QByteArray::fromHex(signature);
    const BCRYPT_ECCKEY_BLOB header{BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32};
    auto blob = QByteArray(reinterpret_cast<const char *>(&header), sizeof(header)) + QByteArray::fromHex(publicKey);
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_KEY_HANDLE key = nullptr;
    const auto bytes = [](QByteArray &data) { return reinterpret_cast<PUCHAR>(data.data()); };
    const bool valid = BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0))
        && BCRYPT_SUCCESS(BCryptImportKeyPair(algorithm, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key, bytes(blob), ULONG(blob.size()), 0))
        && BCRYPT_SUCCESS(BCryptVerifySignature(key, nullptr, bytes(digest), ULONG(digest.size()), bytes(raw), ULONG(raw.size()), 0));
    if (key) BCryptDestroyKey(key);
    if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
    return valid;
}

void removeOldUpdates(const QString &parent)
{
    static const QRegularExpression ours("^\\.folitex-update-[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}$");
    const auto filter = QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot;
    for (const auto &name : QDir(parent).entryList({".folitex-update-*"}, filter))
    {
        const QString path = QDir(parent).filePath(name);
        if (!ours.match(name).hasMatch()) continue;
        const auto known = [&]
        {
            for (const auto &child : QDir(path).entryList(filter))
                if (!QStringList{"FoliTeX", "previous", "update.zip", helper}.contains(child)) return false;
            QDirIterator entries(path, filter, QDirIterator::Subdirectories);
            while (entries.hasNext()) // never delete through a junction
                if (GetFileAttributesW(QDir::toNativeSeparators(entries.next()).toStdWString().c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)
                    return false; // also when the attributes cannot be read
            return !QFileInfo::exists(path + "/previous") || regularTree(path + "/previous");
        };
        // A download or installation in progress keeps the folder open without sharing deletion, so this fails.
        HANDLE handle = CreateFileW(QDir::toNativeSeparators(path).toStdWString().c_str(), DELETE | FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (handle == INVALID_HANDLE_VALUE) continue;
        FILE_ATTRIBUTE_TAG_INFO info{};
        const bool plain = GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &info, sizeof(info))
            && (info.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT);
        CloseHandle(handle);
        if (plain && known()) QDir(path).removeRecursively();
    }
}

QString stagePackage(const QString &file, const QString &destination)
{
    return unpack(file, destination);
}

QString testSecureStaging(const QString &parent, QString &stagingPath)
{
    StagingDirectory staging(parent);
    if (!staging.isValid()) return "Could not create an owner-only staging directory.";
    stagingPath = staging.path();
    const auto native = QDir::toNativeSeparators(stagingPath).toStdWString();
    const auto moved = QDir::toNativeSeparators(stagingPath + "-moved").toStdWString();
    if (MoveFileExW(native.c_str(), moved.c_str(), 0))
        return "The staging directory could be renamed while pinned.";
    QFile probe(staging.filePath("probe.txt"));
    if (!probe.open(QIODevice::WriteOnly | QIODevice::NewOnly) || probe.write("verified") != 8)
        return "Could not write a fixture file in secure staging.";
    return {};
}

void attach(QMainWindow &window, QMenu &helpMenu, std::function<void(const QString &)> notify)
{
    if (updateKey.isEmpty() || QSysInfo::buildCpuArchitecture() != "x86_64") return;
    const QString installation = QCoreApplication::applicationDirPath();
    const QString native = QDir::toNativeSeparators(installation);
    if (native.size() < 4 || native[1] != ':' || GetDriveTypeW(native.left(3).toStdWString().c_str()) != DRIVE_FIXED)
        return;
    // Reject junctions in every ancestor, including the installation directory.
    QDir directory(installation);
    do
    {
        const auto path = QDir::toNativeSeparators(directory.absolutePath()).toStdWString();
        const auto attributes = GetFileAttributesW(path.c_str());
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return;
    } while (directory.cdUp());
    if (!QFileInfo::exists(installation + '/' + marker) || !QFileInfo::exists(installation + '/' + helper)) return;
    QSslSocket::setActiveBackend("schannel");
    new Controller(window, helpMenu, installation, std::move(notify));
}
}
