#pragma once

#include <QVariantMap>

#include "filepicker.h"

class QDBusMessage;
class QDBusPendingCallWatcher;

class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    bool active() const override { return m_pendingAction != Action::None; }
    void cancelActiveRequest() override;
    void openVideo() override;
    void openProject() override;
    void saveProject(const QUrl &suggestedUrl) override;
    void exportVideo(const QUrl &suggestedUrl, const QList<int> &scaleHeights, int selectedHeight) override;

private slots:
    void handleResponse(uint response, const QVariantMap &results, const QDBusMessage &message);

private:
    enum class Action {
        None,
        Open,
        OpenProject,
        SaveProject,
        ConfirmProjectSuffix,
        Export
    };

    void requestProjectSave(const QUrl &suggestedUrl, Action action);
    void requestFile(const QString &method, const QString &title,
                     QVariantMap options, Action action, int scaleHeight = 0);
    bool connectToRequestPath(const QString &path);
    void clearPending(Action nextAction = Action::None);
    // Best-effort Close of the pending portal request, if there is one.
    void closePendingRequest();

    QString m_pendingPath;
    Action m_pendingAction = Action::None;
    int m_pendingScaleHeight = 0;
    // Bumped per request, so a late reply for a replaced request is ignored.
    int m_pendingGeneration = 0;
    QDBusPendingCallWatcher *m_pendingWatcher = nullptr;
};
