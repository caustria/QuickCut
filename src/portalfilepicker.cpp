#include "portalfilepicker.h"

#include "projectfile.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusArgument>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFileInfo>
#include <QRandomGenerator>
#include <QStandardPaths>

namespace {
struct PortalFilterRule {
    uint type;
    QString pattern;
};

using PortalFilterRules = QList<PortalFilterRule>;

struct PortalFileFilter {
    QString name;
    PortalFilterRules rules;
};

using PortalFileFilters = QList<PortalFileFilter>;

// The portal's combo-box "choices" option: (id, label, [(option-id, option-label)], initial).
struct PortalChoiceOption {
    QString id;
    QString label;
};

using PortalChoiceOptions = QList<PortalChoiceOption>;

struct PortalChoice {
    QString id;
    QString label;
    PortalChoiceOptions options;
    QString initial;
};

using PortalChoices = QList<PortalChoice>;

QDBusArgument &operator<<(QDBusArgument &argument, const PortalFilterRule &rule) {
    argument.beginStructure();
    argument << rule.type << rule.pattern;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalFilterRule &rule) {
    argument.beginStructure();
    argument >> rule.type >> rule.pattern;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const PortalFileFilter &filter) {
    argument.beginStructure();
    argument << filter.name << filter.rules;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalFileFilter &filter) {
    argument.beginStructure();
    argument >> filter.name >> filter.rules;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const PortalChoiceOption &option) {
    argument.beginStructure();
    argument << option.id << option.label;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalChoiceOption &option) {
    argument.beginStructure();
    argument >> option.id >> option.label;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const PortalChoice &choice) {
    argument.beginStructure();
    argument << choice.id << choice.label << choice.options << choice.initial;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalChoice &choice) {
    argument.beginStructure();
    argument >> choice.id >> choice.label >> choice.options >> choice.initial;
    argument.endStructure();
    return argument;
}

void registerPortalFilterTypes() {
    static const bool registered = [] {
        qDBusRegisterMetaType<PortalFilterRule>();
        qDBusRegisterMetaType<PortalFilterRules>();
        qDBusRegisterMetaType<PortalFileFilter>();
        qDBusRegisterMetaType<PortalFileFilters>();
        qDBusRegisterMetaType<PortalChoiceOption>();
        qDBusRegisterMetaType<PortalChoiceOptions>();
        qDBusRegisterMetaType<PortalChoice>();
        qDBusRegisterMetaType<PortalChoices>();
        return true;
    }();
    Q_UNUSED(registered);
}

PortalFileFilter videoFilter() {
    return {
        QCoreApplication::translate("PortalFilePicker", "Video files"),
        {
            {1, QStringLiteral("video/*")},
            {0, QStringLiteral("*.avi")},
            {0, QStringLiteral("*.m4v")},
            {0, QStringLiteral("*.mkv")},
            {0, QStringLiteral("*.mov")},
            {0, QStringLiteral("*.mp4")},
            {0, QStringLiteral("*.mpeg")},
            {0, QStringLiteral("*.mpg")},
            {0, QStringLiteral("*.webm")},
        },
    };
}

PortalFileFilters videoFilters() {
    return {
        videoFilter(),
        {QCoreApplication::translate("PortalFilePicker", "All files"), {{0, QStringLiteral("*")}}},
    };
}

PortalFileFilter mp4Filter() {
    return {QCoreApplication::translate("PortalFilePicker", "MP4 video"), {{0, QStringLiteral("*.mp4")}}};
}

PortalFileFilters mp4Filters() {
    return {mp4Filter()};
}

PortalFileFilter projectFilter() {
    PortalFileFilter result{QCoreApplication::translate("PortalFilePicker", "QuickCut project"), {}};
    // Portal globs match case-sensitively even on desktop environments that
    // display these as native filters. Match the same suffixes as the loader.
    for (const auto &pattern : projectfile::projectNamePatterns()) {
        QString insensitive;
        for (const auto c : pattern) {
            if (c.isLetter()) {
                insensitive += '[';
                insensitive += c.toLower();
                insensitive += c.toUpper();
                insensitive += ']';
            } else {
                insensitive += c;
            }
        }
        result.rules.append({0, insensitive});
    }
    return result;
}

QString portalToken() {
    return QStringLiteral("omacut_%1").arg(QRandomGenerator::global()->generate());
}

QByteArray portalPathBytes(const QString &path) {
    QByteArray bytes = path.toUtf8();
    bytes.append('\0');
    return bytes;
}

QString openFolder() {
    const QString videos = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    return QDir(videos).exists() ? videos : QDir::homePath();
}
}

PortalFilePicker::PortalFilePicker(QObject *parent) : FilePicker(parent) {
    registerPortalFilterTypes();
}

PortalFilePicker::~PortalFilePicker() {
    closePendingRequest();
}

void PortalFilePicker::openVideo() {
    QVariantMap options;
    options.insert(QStringLiteral("accept_label"), tr("Open"));
    options.insert(QStringLiteral("modal"), true);
    options.insert(QStringLiteral("multiple"), false);
    options.insert(QStringLiteral("current_folder"), portalPathBytes(openFolder()));
    options.insert(QStringLiteral("filters"), QVariant::fromValue(videoFilters()));
    options.insert(QStringLiteral("current_filter"), QVariant::fromValue(videoFilter()));

    requestFile(QStringLiteral("OpenFile"), tr("Open Video File"), options, Action::Open);
}

void PortalFilePicker::openProject() {
    QVariantMap opts;
    opts.insert(QStringLiteral("modal"), true);
    opts.insert(QStringLiteral("multiple"), false);
    opts.insert(QStringLiteral("current_folder"), portalPathBytes(openFolder()));
    opts.insert(QStringLiteral("filters"), QVariant::fromValue(PortalFileFilters{projectFilter()}));
    requestFile(QStringLiteral("OpenFile"), tr("Open Project"), opts, Action::OpenProject);
}

void PortalFilePicker::saveProject(const QUrl &suggestedUrl) {
    requestProjectSave(suggestedUrl, Action::SaveProject);
}

void PortalFilePicker::requestProjectSave(const QUrl &suggestedUrl, Action action) {
    const QFileInfo target(suggestedUrl.toLocalFile());
    QVariantMap opts;
    opts.insert(QStringLiteral("modal"), true);
    opts.insert(QStringLiteral("current_folder"), portalPathBytes(target.absolutePath()));
    opts.insert(QStringLiteral("current_name"), target.fileName());
    opts.insert(QStringLiteral("filters"), QVariant::fromValue(PortalFileFilters{projectFilter()}));
    requestFile(QStringLiteral("SaveFile"), tr("Save Project"), opts, action);
}

void PortalFilePicker::exportVideo(const QUrl &suggestedUrl, const QList<int> &scaleHeights, int) {
    const QFileInfo target(suggestedUrl.toLocalFile());

    QVariantMap options;
    options.insert(QStringLiteral("accept_label"), tr("Export"));
    options.insert(QStringLiteral("modal"), true);
    options.insert(QStringLiteral("current_folder"), portalPathBytes(target.absolutePath()));
    options.insert(QStringLiteral("current_name"), target.fileName());
    options.insert(QStringLiteral("filters"), QVariant::fromValue(mp4Filters()));
    options.insert(QStringLiteral("current_filter"), QVariant::fromValue(mp4Filter()));

    // A "Quality" combo in the save dialog, only when there's a real downscale
    // to offer — sources at or below 720p just export as they are.
    if (!scaleHeights.isEmpty()) {
        PortalChoiceOptions qualities = {{QStringLiteral("original"), tr("Original")}};
        for (const int height : scaleHeights)
            qualities.append({QString::number(height), QStringLiteral("%1p").arg(height)});
        options.insert(QStringLiteral("choices"),
                       QVariant::fromValue(PortalChoices{{QStringLiteral("quality"),
                                                          tr("Quality"),
                                                          qualities,
                                                          QStringLiteral("original")}}));
    }

    requestFile(QStringLiteral("SaveFile"), tr("Save Video File"),
                options, Action::Export);
}

bool PortalFilePicker::connectToRequestPath(const QString &path) {
    m_pendingPath = path;
    return QDBusConnection::sessionBus().connect(
        QStringLiteral("org.freedesktop.portal.Desktop"), m_pendingPath,
        QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
        this, SLOT(handleResponse(uint,QVariantMap,QDBusMessage)));
}

void PortalFilePicker::closePendingRequest() {
    if (m_pendingPath.isEmpty())
        return;
    // Send directly rather than through QDBusInterface, whose constructor
    // blocks on synchronous Introspect and could stall shutdown if the portal hung.
    QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.portal.Desktop"), m_pendingPath,
        QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Close")));
}

void PortalFilePicker::requestFile(const QString &method, const QString &title,
                                   QVariantMap options, Action action) {
    // A request whose Response never arrives (the portal crashed or was
    // killed with the dialog up) must not wedge every later dialog behind
    // it: close the stuck one best-effort and replace it.
    const bool wasActive = active();
    if (wasActive) {
        if (action != Action::ConfirmProjectSuffix)
            closePendingRequest();
        // The suffix follow-up replaces an answered dialog. Other actions
        // replace an unanswered one. Keep editing disabled during either
        // handoff and only unlock when the final request finishes.
        clearPending(action);
    }

    QDBusConnection bus = QDBusConnection::sessionBus();
    QDBusInterface portal(QStringLiteral("org.freedesktop.portal.Desktop"),
                          QStringLiteral("/org/freedesktop/portal/desktop"),
                          QStringLiteral("org.freedesktop.portal.FileChooser"),
                          bus);
    if (!portal.isValid()) {
        clearPending();
        emit failed(tr("The XDG desktop portal file chooser is not available."));
        return;
    }

    // Subscribe to the Response signal at the request path the portal will
    // derive from our handle_token *before* making the call, so a response
    // can't slip past while our match rule is still being installed.
    const QString token = portalToken();
    options.insert(QStringLiteral("handle_token"), token);
    QString sender = bus.baseService().mid(1);
    sender.replace(QLatin1Char('.'), QLatin1Char('_'));
    const QString predictedPath =
        QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);

    if (!connectToRequestPath(predictedPath)) {
        clearPending();
        emit failed(tr("Could not listen for the portal file picker response."));
        return;
    }

    m_pendingAction = action;
    const int generation = ++m_pendingGeneration;
    auto *watcher = new QDBusPendingCallWatcher(
        portal.asyncCall(method, QString(), title, options), this);
    m_pendingWatcher = watcher;

    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, generation]() {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_pendingWatcher == watcher)
            m_pendingWatcher = nullptr;

        // Superseded by a newer request, or a response may already have
        // been handled while the reply was in flight.
        if (generation != m_pendingGeneration || m_pendingAction == Action::None)
            return;

        if (reply.isError()) {
            clearPending();
            emit failed(tr("The portal file picker failed: %1")
                            .arg(reply.error().message()));
            return;
        }

        // Old portal versions can hand back a different request path than the
        // handle_token predicts; move our subscription over if so.
        const QString actualPath = reply.value().path();
        if (actualPath != m_pendingPath) {
            QDBusConnection::sessionBus().disconnect(
                QStringLiteral("org.freedesktop.portal.Desktop"), m_pendingPath,
                QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
                this, SLOT(handleResponse(uint,QVariantMap,QDBusMessage)));
            if (!connectToRequestPath(actualPath)) {
                clearPending();
                emit failed(tr("Could not listen for the portal file picker response."));
            }
        }
    });
    if (!wasActive)
        emit pendingChanged();
}

void PortalFilePicker::handleResponse(uint response, const QVariantMap &results,
                                      const QDBusMessage &message) {
    // A response already queued when we superseded its dialog cannot act as
    // the new dialog's confirmation.
    if (!active() || message.path() != m_pendingPath)
        return;
    const Action action = m_pendingAction;
    const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
    if (response != 0 || uris.isEmpty()) {
        clearPending();
        return;
    }

    const QUrl url(uris.first());
    if (action == Action::SaveProject && url.isLocalFile() && url.host().isEmpty()) {
        const QString path = url.toLocalFile();
        const QFileInfo target(path);
        const QString name = target.fileName();
        if (QDir::isAbsolutePath(path) && !path.startsWith(QLatin1String("//"))
            && !name.isEmpty() && !name.contains('.')) {
            // The first dialog confirmed the extensionless path, not the
            // possibly existing .qcut path. Ask again and never save a
            // name other than the exact path returned by a dialog.
            requestProjectSave(QUrl::fromLocalFile(
                target.dir().filePath(name + "." + projectfile::defaultSuffix)),
                Action::ConfirmProjectSuffix);
            return;
        }
    }
    clearPending();
    if (action == Action::Open) {
        emit openSelected(url);
        return;
    }
    if (action == Action::OpenProject) {
        emit projectOpenSelected(url);
        return;
    }
    if (action == Action::SaveProject || action == Action::ConfirmProjectSuffix) {
        emit projectSaveSelected(url);
        return;
    }
    if (action != Action::Export)
        return;

    // The chosen quality rides along in the response: [("quality", "1080")],
    // with "original" (or no choices at all) meaning no downscale.
    int scaleHeight = 0;
    const QVariant choicesVar = results.value(QStringLiteral("choices"));
    if (choicesVar.canConvert<QDBusArgument>()) {
        const QDBusArgument arg = choicesVar.value<QDBusArgument>();
        arg.beginArray();
        while (!arg.atEnd()) {
            QString id;
            QString value;
            arg.beginStructure();
            arg >> id >> value;
            arg.endStructure();
            if (id == QStringLiteral("quality"))
                scaleHeight = value.toInt();  // "original" parses to 0
        }
        arg.endArray();
    }
    emit exportSelected(url, scaleHeight);
}

void PortalFilePicker::clearPending(Action nextAction) {
    const bool wasActive = active();
    // A caller that never gets its reply must not outlive the request it
    // belonged to (repeated stuck requests would otherwise pile them up).
    if (m_pendingWatcher) {
        m_pendingWatcher->deleteLater();
        m_pendingWatcher = nullptr;
    }
    if (!m_pendingPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(
            QStringLiteral("org.freedesktop.portal.Desktop"), m_pendingPath,
            QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
            this, SLOT(handleResponse(uint,QVariantMap,QDBusMessage)));
    }

    m_pendingPath.clear();
    m_pendingAction = nextAction;
    if (wasActive != active())
        emit pendingChanged();
}
