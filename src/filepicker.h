#pragma once

#include <QList>
#include <QObject>
#include <QUrl>

class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~FilePicker() = default;

    // Linux can supersede a pending portal request; Windows dialogs retain ownership.
    virtual bool pending() const { return false; }
    // Editing must also stop during a supersedable Linux request.
    virtual bool active() const { return pending(); }
    // Only supersedable pickers implement cancellation. Native modal pickers
    // retain ownership until their dialog is answered.
    virtual void cancelActiveRequest() {}
    virtual void openVideo() = 0;
    virtual void openProject() = 0;
    virtual void saveProject(const QUrl &suggestedUrl) = 0;
    // The app already chose selectedHeight (0 for Original); scaleHeights
    // are the allowed downscales, matched by min(width, height) of the source.
    virtual void exportVideo(const QUrl &suggestedUrl, const QList<int> &scaleHeights,
                             int selectedHeight = 0) = 0;

signals:
    void pendingChanged();
    void projectOpenSelected(const QUrl &url);
    void projectSaveSelected(const QUrl &url);
    void openSelected(const QUrl &url);
    // scaleHeight is 0 for "Original", otherwise the chosen short-side size.
    void exportSelected(const QUrl &url, int scaleHeight);
    void failed(const QString &message);
};
