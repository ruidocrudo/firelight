/***********************************************************************
 * SPDX-FileCopyrightText: 2003-2004 Max Howell <max.howell@methylblue.com>
 * SPDX-FileCopyrightText: 2008-2009 Martin Sandsmark <martin.sandsmark@kde.org>
 * SPDX-FileCopyrightText: 2017-2022 Harald Sitter <sitter@kde.org>
 *
 * SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
 ***********************************************************************/

#include "mainContext.h"

#include <KAboutData>
#include <KActionCollection>
#include <KIO/DeleteJob>
#include <KIO/Global> // upUrl
#include <KIO/OpenUrlJob>
#include <KLocalizedString>
#include <KMessageBox> //::start()
#include <KTerminalLauncherJob>
#include <KUrlMimeData>

#include <QAbstractListModel>
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFileDialog>
#include <QMimeData>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QStandardPaths>

#include "define.h"
#include "historyAction.h"
#include "radialMap/item.h"
#include "radialMap/radialMap.h"
#include "radialMap/segmentModel.h"
#include "scan.h"
#include "settingsDialog.h"

namespace Filelight
{

class FileModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QUrl url READ url NOTIFY treeChanged /* dervies from tree */)

public:
    Q_SIGNAL void treeChanged();
    std::shared_ptr<Folder> m_tree;

    void setTree(const std::shared_ptr<Folder> &tree)
    {
        beginResetModel();
        m_tree = tree;
        Q_EMIT treeChanged();
        endResetModel();
    }

    QUrl url() const
    {
        if (m_tree) {
            return m_tree->url();
        }
        return {};
    }

public:
    enum class Role { HumanReadableSize = Qt::UserRole, IsFolder, URL, Segment };
    Q_ENUM(Role);

    using QAbstractListModel::QAbstractListModel;

    [[nodiscard]] int rowCount(const QModelIndex &parent) const override
    {
        if (!m_tree) {
            return 0;
        }
        return m_tree->files.size();
    }

    [[nodiscard]] QVariant data(const QModelIndex &index, int intRole) const override
    {
        if (!index.isValid() || !m_tree) {
            return {};
        }
        const auto row = index.row();
        const auto &file = m_tree->files.at(row);
        switch (intRole) {
        case Qt::DisplayRole:
            return file->displayName();
        }

        switch (static_cast<Role>(intRole)) {
        case Role::HumanReadableSize:
            return file->humanReadableSize();
        case Role::IsFolder:
            return file->isFolder();
        case Role::URL:
            return file->url();
        case Role::Segment:
            return file->segment();
        }

        return {};
    }

    [[nodiscard]] QHash<int, QByteArray> roleNames() const override
    {
        static QHash<int, QByteArray> roles;
        if (!roles.isEmpty()) {
            return roles;
        }

        roles = QAbstractListModel::roleNames();
        const QMetaEnum roleEnum = QMetaEnum::fromType<Role>();
        for (int i = 0; i < roleEnum.keyCount(); ++i) {
            const int value = roleEnum.value(i);
            Q_ASSERT(value != -1);
            roles[static_cast<int>(value)] = QByteArray("ROLE_") + roleEnum.valueToKey(value);
        }
        return roles;
    }
};

class ContextMenuContext : public QObject
{
    Q_OBJECT
public:
    using QObject::QObject;

public Q_SLOTS:
    void openTerminal(RadialMap::Segment *segment)
    {
        auto *job = new KTerminalLauncherJob(QString(), this);
#warning todo
        // job->setUiDelegate(new KDialogJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, nullptr));
        job->setWorkingDirectory(segment->url().path());
        job->start();
    }

    void doNotScan(RadialMap::Segment *segment)
    {
        if (!Config::skipList.contains(segment->url().toLocalFile())) {
            Config::skipList.append(segment->url().toLocalFile());
            Config::write();
        }
    }

    void copyClipboard(RadialMap::Segment *segment)
    {
        auto mime = new QMimeData;
        mime->setUrls({segment->url()});
        KUrlMimeData::exportUrlsToPortal(mime);
        QApplication::clipboard()->setMimeData(mime, QClipboard::Clipboard);
    }

    void deleteFile(RadialMap::Segment *segment)
    {
        const QUrl url = segment->url();
        const QString message = segment->isFolder()
            ? i18n("<qt>The folder at <i>'%1'</i> will be <b>recursively</b> and <b>permanently</b> deleted.</qt>", url.toString())
            : i18n("<qt><i>'%1'</i> will be <b>permanently</b> deleted.</qt>", url.toString());
        const int userIntention = KMessageBox::warningContinueCancel(nullptr, message, QString(), KGuiItem(i18n("&Delete"), QStringLiteral("edit-delete")));

        if (userIntention == KMessageBox::Continue) {
            auto job = KIO::del(url);
            connect(job, &KJob::finished, this, [url, job, segment] {
                QApplication::restoreOverrideCursor();
#warning todo
#warning segment can be deleted in the meantime... ugh
                // setEnabled(true);
                // if (!job->error()) {
                //     segment->file()->parent()->remove(m_toBeDeleted->file());
                //     m_toBeDeleted = nullptr;
                //     m_focus = nullptr;
                //     m_map.make(m_tree, true);
                //     Q_EMIT mapChanged();
                //     update();
                // } else {
                //     KMessageBox::error(nullptr, job->errorString(), i18n("Error while deleting"));
                // }
            });
            QApplication::setOverrideCursor(Qt::BusyCursor);
            // setEnabled(false);
        }
    }

    // void deleteJobFinished(KJob *job)
    // {
    //     QApplication::restoreOverrideCursor();
    //     setEnabled(true);
    //     if (!job->error() && m_toBeDeleted) {
    //         m_toBeDeleted->file()->parent()->remove(std::dynamic_pointer_cast<Folder>(m_toBeDeleted->file()));
    //         m_toBeDeleted = nullptr;
    //         m_focus = nullptr;
    //         m_map.make(m_tree, true);
    //         update();
    //     } else {
    //         KMessageBox::error(nullptr, job->errorString(), i18n("Error while deleting"));
    //     }
    // }
};

class DropperItem : public QQuickItem
{
    Q_OBJECT
public:
    explicit DropperItem(QQuickItem *parent = nullptr)
        : QQuickItem(parent)
    {
        setFlag(QQuickItem::ItemAcceptsDrops, true);
    }

    void dropEvent(QDropEvent *e) final
    {
        if (const QList<QUrl> uriList = KUrlMimeData::urlsFromMimeData(e->mimeData()); !uriList.isEmpty()) {
            Q_EMIT urlsDropped(uriList);
        }
    }

    void dragEnterEvent(QDragEnterEvent *e) final
    {
        dragMoveEvent(e);
    }

    void dragMoveEvent(QDragMoveEvent *e) final
    {
        if (const QList<QUrl> uriList = KUrlMimeData::urlsFromMimeData(e->mimeData()); !uriList.isEmpty()) {
            e->acceptProposedAction();
        }
    }

Q_SIGNALS:
    void urlsDropped(const QList<QUrl> &urls);
};

class About : public QObject
{
    Q_OBJECT
    Q_PROPERTY(KAboutData data READ data CONSTANT)
    [[nodiscard]] static KAboutData data()
    {
        return KAboutData::applicationData();
    }

public:
    using QObject::QObject;
};

MainContext::MainContext(QObject *parent)
    : QObject(parent)
    , m_histories(nullptr)
    , m_manager(new ScanManager(this))
{
    Config::read();

    auto engine = new QQmlApplicationEngine(this);

    setupActions(engine);
    connect(m_manager, &ScanManager::aborted, m_histories, &HistoryCollection::stop);

    static auto l10nContext = new KLocalizedContext(engine);
    l10nContext->setTranslationDomain(QStringLiteral(TRANSLATION_DOMAIN));
    engine->rootContext()->setContextObject(l10nContext);

    auto about = new About(this);
    qRegisterMetaType<size_t>("size_t");
    qmlRegisterType<RadialMap::Item>("org.kde.filelight", 1, 0, "RadialMapItem");
    qmlRegisterType<SegmentModel>("org.kde.filelight", 1, 0, "SegmentModel");
    qmlRegisterType<DropperItem>("org.kde.filelight", 1, 0, "DropperItem");
    qmlRegisterSingletonInstance("org.kde.filelight", 1, 0, "About", about);
    qmlRegisterSingletonInstance("org.kde.filelight", 1, 0, "ScanManager", m_manager);
    qmlRegisterSingletonInstance("org.kde.filelight", 1, 0, "MainContext", this);
    auto fileModel = new FileModel(this);
    qmlRegisterSingletonInstance("org.kde.filelight", 1, 0, "FileModel", fileModel);
    connect(m_manager, &ScanManager::completed, fileModel, [fileModel](const std::shared_ptr<Folder> &tree) {
        fileModel->setTree(tree);
    });
    auto contextMenuContext = new ContextMenuContext(this);
    qmlRegisterSingletonInstance("org.kde.filelight", 1, 0, "ContextMenuContext", contextMenuContext);

    // Do not initialize the map too early. It causes crashes on exit. Unclear why, probably a lifetime problem deep inside the retrofitted map. May be fixable
    // with enough brain juice.
    qmlRegisterSingletonType<RadialMap::Map>("org.kde.filelight", 1, 0, "RadialMap", [](QQmlEngine *engine, QJSEngine *scriptEngine) -> QObject * {
        Q_UNUSED(engine)
        Q_UNUSED(scriptEngine)
        QQmlEngine::setObjectOwnership(RadialMap::Map::instance(), QQmlEngine::CppOwnership);
        return RadialMap::Map::instance();
    });
    ;

    engine->setInitialProperties({
        {QStringLiteral("inSandbox"),
         !QStandardPaths::locate(QStandardPaths::RuntimeLocation, QStringLiteral("flatpak-info")).isEmpty() || qEnvironmentVariableIsSet("SNAP")},
    });

    const QUrl mainUrl(QStringLiteral("qrc:/ui/main.qml"));
    QObject::connect(
        engine,
        &QQmlApplicationEngine::objectCreated,
        this,
        [mainUrl](QObject *obj, const QUrl &objUrl) {
            if (!obj && mainUrl == objUrl) {
                qWarning() << "Failed to load QML dialog.";
                abort();
            }
        },
        Qt::QueuedConnection);
    engine->load(mainUrl);
}

void MainContext::scan(const QUrl &u)
{
    slotScanUrl(u);
}

void MainContext::setupActions(QQmlApplicationEngine *engine) // singleton function
{
    // Only here to satisfy the HistoryCollection. TODO: revise historycollection
    auto ac = new KActionCollection(this, QStringLiteral("dummycollection"));

    m_histories = new HistoryCollection(ac, this);

    for (const auto &name : {QStringLiteral("go_back"), QStringLiteral("go_forward")}) {
        // Synthesize actions
        auto action = ac->action(name);
        Q_ASSERT(action);
        QQmlComponent component(engine, QUrl(QStringLiteral("qrc:/ui/Action.qml")));
        QObject *object = component.create();
        Q_ASSERT(object);
        object->setProperty("iconName", action->icon().name());
        object->setProperty("text", action->text());
        connect(object, SIGNAL(triggered()), action, SIGNAL(triggered()));
        connect(action, &QAction::changed, object, [action, object] {
            object->setProperty("enabled", action->isEnabled());
        });
        object->setProperty("enabled", action->isEnabled());
        object->setProperty("shortcut", action->shortcut());

        addHistoryAction(object);
    }

    connect(m_histories, &HistoryCollection::activated, this, &MainContext::slotScanUrl);
}

void MainContext::slotScanFolder()
{
    slotScanUrl(QFileDialog::getExistingDirectoryUrl(nullptr, i18n("Select Folder to Scan"), url()));
}

void MainContext::slotScanHomeFolder()
{
    slotScanPath(QDir::homePath());
}

void MainContext::slotScanRootFolder()
{
    slotScanPath(QDir::rootPath());
}

void MainContext::slotUp()
{
    const auto downUrl = url();
    auto upUrl = KIO::upUrl(downUrl);
#ifdef Q_OS_WINDOWS
    if (upUrl.path() == QLatin1Char('/')) { // root means nothing on windows
        upUrl = downUrl;
    }
#endif
    slotScanUrl(upUrl);
}

bool MainContext::slotScanPath(const QString &path)
{
    return slotScanUrl(QUrl::fromUserInput(path));
}

bool MainContext::slotScanUrl(const QUrl &url)
{
    const QUrl oldUrl = this->url();

    if (openUrl(url)) {
        m_histories->push(oldUrl);
        return true;
    }
    return false;
}

void MainContext::urlAboutToChange() const
{
    // called when part's URL is about to change internally
    // the part will then create the Map and emit completed()

    m_histories->push(url());
}

bool MainContext::openUrl(const QUrl &u)
{
    // TODO everyone hates dialogs, instead render the text in big fonts on the Map
    // TODO should have an empty QUrl until scan is confirmed successful
    // TODO probably should set caption to QString::null while map is unusable

#define KMSG(s) KMessageBox::information(nullptr, s)

    QUrl uri = u.adjusted(QUrl::NormalizePathSegments);
    const QString localPath = uri.toLocalFile();
    const bool isLocal = uri.isLocalFile();

    if (uri.isEmpty()) {
        // do nothing, chances are the user accidentally pressed ENTER
    } else if (!uri.isValid()) {
        KMSG(i18n("The entered URL cannot be parsed; it is invalid."));
    } else if (isLocal && !QDir::isAbsolutePath(localPath)) {
        KMSG(i18n("Filelight only accepts absolute paths, eg. /%1", localPath));
    } else if (isLocal && !QDir(localPath).exists()) {
        KMSG(i18n("Folder not found: %1", localPath));
    } else if (isLocal && !QDir(localPath).isReadable()) {
        KMSG(i18n("Unable to enter: %1\nYou do not have access rights to this location.", localPath));
    } else {
        const bool success = start(uri);
        if (success) {
            setUrl(uri);
        }
        return success;
    }

    qDebug() << "failed to openurl" << u;
    return false;
}

QString MainContext::prettyUrl(const QUrl &url) const
{
    return url.isLocalFile() ? QDir::toNativeSeparators(url.toLocalFile()) : url.toString();
}

void MainContext::updateURL(const QUrl &u)
{
    if (m_manager->running()) {
        m_manager->abort();
    }

    if (u == url()) {
        m_manager->emptyCache(); // same as rescan()
    }

    // do this last, or it breaks Konqi location bar
    setUrl(u);
}

void MainContext::rescanSingleDir(const QUrl &dirUrl) const
{
    if (m_manager->running()) {
        m_manager->abort();
    }

    m_manager->invalidateCacheFor(dirUrl);
    start(url());
}

QUrl MainContext::url() const
{
    return m_url;
}

void MainContext::setUrl(const QUrl &url)
{
    m_url = url;
    Q_EMIT urlChanged();
}

void MainContext::configFilelight() const
{
    auto dialog = new SettingsDialog(nullptr);

    connect(dialog, &SettingsDialog::canvasIsDirty, this, &MainContext::canvasIsDirty);
    connect(dialog, &SettingsDialog::mapIsInvalid, m_manager, &ScanManager::emptyCache);

    dialog->show(); // deletes itself
}

bool MainContext::start(const QUrl &url) const
{
    if (m_manager->running()) {
        m_manager->abort();
    }
    return m_manager->start(url);
}

void MainContext::addHistoryAction(QObject *action)
{
    m_historyActions.append(action);
    Q_EMIT historyActionsChanged();
}

void MainContext::connectMapItem(QObject *mapItem) const
{ // we transfer shared_ptrs around, let's not do it via qml, we can't check if it is nullptr there
    auto item = qobject_cast<RadialMap::Item *>(mapItem);
    Q_ASSERT(item);
    connect(m_manager, &ScanManager::completed, item, [item](const auto &tree) {
        if (tree) {
            item->create(tree);
        }
    });
}
} // namespace Filelight

#include "mainContext.moc"
