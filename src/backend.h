#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <QVideoSink>
#include <QVideoFrame>
#include <QVariantList>

#include <functional>

#include "ffmpeg.h"
#include "timeline.h"

class ThumbProvider;
class FilePicker;

// The bridge between QML and the ffmpeg/ffprobe layer. Holds the loaded
// videos and the clips cut from them, and drives export.
class Backend : public QObject {
    Q_OBJECT
    // The first video, which names the project. The first clip's video sets the export's frame.
    Q_PROPERTY(QUrl source READ source NOTIFY infoChanged)
    // Each video a clip can come from, by source index: {url, thumbKey}.
    Q_PROPERTY(QVariantList videos READ videoList NOTIFY videosChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool fileDialogOpen READ fileDialogOpen NOTIFY fileDialogChanged)
    Q_PROPERTY(bool filePickerActive READ filePickerActive NOTIFY fileDialogChanged)
    Q_PROPERTY(bool probing READ probing NOTIFY busyChanged)
    Q_PROPERTY(bool exporting READ exporting NOTIFY busyChanged)
    Q_PROPERTY(QUrl projectUrl READ projectUrl NOTIFY projectChanged)
    Q_PROPERTY(bool projectDirty READ projectDirty NOTIFY projectChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QObject *timeline READ timeline CONSTANT)

public:
    explicit Backend(ThumbProvider *provider, QObject *parent = nullptr);
    explicit Backend(ThumbProvider *provider, FilePicker *filePicker,
                     QObject *parent = nullptr);
    ~Backend() override;

    QUrl source() const { return m_videos.isEmpty() ? QUrl() : m_videos.first().url; }
    QUrl projectUrl() const { return m_projectUrl; }
    bool projectDirty() const { return m_timeline.clips() != m_savedClips; }
    QVariantList videoList() const { return m_videoList; }
    // Busy while exporting or while a probe is in flight: either way the
    // set of videos is about to change, so opening or adding must wait.
    bool busy() const { return m_busy || m_probing; }
    bool fileDialogOpen() const;
    bool filePickerActive() const;
    bool probing() const { return m_probing; }
    bool exporting() const { return m_busy; }
    QString status() const { return m_status; }
    Timeline *timeline() { return &m_timeline; }

    // Start over with a video. Probing runs off the UI thread: false means
    // refused outright (busy, or not an absolute local path); the outcome
    // itself arrives via infoChanged or loadError.
    bool load(const QUrl &url);
    bool loadProject(const QUrl &url);
    bool saveProject(const QUrl &url);
    // Add a video as a clip after the one under t, sequence seconds. Like
    // load(), the probe finishes in the background.
    bool addVideo(const QUrl &url, double t);
    // Add several videos in order, each after the previous one lands, the
    // way a multi-file drop should behave. Failures are skipped; once the
    // batch settles, skippedVideos says how many, if any loaded.
    Q_INVOKABLE bool addVideos(const QVariantList &urls, double t);

    // Open native desktop file dialogs.
    Q_INVOKABLE void openVideoDialog();
    Q_INVOKABLE void addVideoDialog(double t);
    Q_INVOKABLE void openProjectDialog();
    Q_INVOKABLE void saveProjectDialog(bool saveAs = false);
    // Exports the clips as they are when the dialog opens.
    Q_INVOKABLE QVariantList exportQualityChoices() const;
    Q_INVOKABLE void cancelSupersedableFilePicker();
    Q_INVOKABLE void copyExportPath(const QString &path);
    Q_INVOKABLE void exportDialog(int selectedHeight = 0);

    // Suggested "<name>_trimmed.mp4" target next to the source.
    QUrl suggestedExportUrl() const;
    // Saves the frame under t (seconds along the edit) as a PNG next to that
    // clip's video, in the background. One at a time; frameSaved or
    // frameFailed says how it went.
    Q_INVOKABLE void saveFrame(double t);
    // Resolve the adjacent displayed frame without blocking the UI.
    Q_INVOKABLE void stepFrame(double t, int direction);
    Q_INVOKABLE bool previewFrameMatches(QVideoSink *sink, int targetMs) const;

    // Write the clips to dst. A non-zero scaleHeight downscales the shorter
    // side to that size.
    void exportClips(const QUrl &dst, const edit::Clips &clips, int scaleHeight = 0);

    // The downscale heights worth offering for a source: only ones strictly
    // below the source's shorter side, so exports never upscale.
    static QList<int> exportHeights(int width, int height);

signals:
    void infoChanged();
    void projectChanged();
    void projectError(const QString &message);
    void projectSaved(const QString &path);
    void videosChanged();
    void busyChanged();
    void fileDialogChanged();
    void statusChanged();
    void exportDone(const QString &path);
    void exportFailed(const QString &message);
    void exportRecovered(const QString &path);
    void frameStepped(double from, double to);
    void frameStepFailed(const QString &message);
    void frameSaved(const QString &path);
    void frameFailed(const QString &message);
    void loadError(const QString &message);
    // An export over one of its own videos saved, but the saved file
    // wouldn't reopen, so the clips no longer match it.
    void exportReopenFailed();
    // An addVideos batch settled with some videos loaded and this many
    // skipped, so the UI can summarize instead of stacking errors.
    void skippedVideos(int count);

private:
    void setBusy(bool busy);
    void setStatus(const QString &status);
    void failExport(const QString &tmpPath, const QString &message);
    void wireFilePicker();

    struct Video {
        ffmpeg::VideoInfo info;
        QUrl url;
        int thumbKey = 0;
        QList<double> frameTimes;
    };
    // Whether url is an absolute local file ffprobe can safely be handed,
    // putting its path in path; if not, says why with a loadError.
    bool checkedPath(const QUrl &url, QString *path);
    struct PendingVideo {
        QUrl url;
        QString path;
        double addAt = 0.0;
        bool adding = false;
        bool chain = false;
        bool exportReload = false;
        int batch = 0;
    };
    // Queues a probe and starts it if none is running. Probes run one at a
    // time, in queue order, on a worker thread.
    void enqueueVideo(const PendingVideo &pending);
    void startNextProbe();
    // Applies a finished probe on the UI thread, then starts the next one.
    void applyProbe(const PendingVideo &pending, const ffmpeg::VideoInfo &info);
    // One step of saving a frame: runs program, then done with its output.
    // A failure ends the save, removing partPath if given.
    void runSaveFrameStep(const QString &program, const QStringList &args,
                      std::function<void(const QByteArray &)> done,
                      const QString &partPath = QString());
    // Whether path is the file behind one of the loaded videos.
    bool isVideoPath(const QString &path) const;

    ThumbProvider *m_provider;
    FilePicker *m_filePicker;
    Timeline m_timeline;
    QUrl m_projectUrl;
    edit::Clips m_savedClips;
    quint64 m_editRevision = 0;
    quint64 m_openProjectRevision = 0;
    quint64 m_openVideoRevision = 0;
    void refreshVideoList();
    QList<Video> m_videos;
    QVariantList m_videoList;
    int m_nextThumbKey = 0;
    // The open dialog adds a video at this sequence time, rather than starting over.
    bool m_adding = false;
    double m_addAt = 0.0;
    edit::Clips m_exportDialogClips;
    bool m_busy = false;
    bool m_probing = false;
    QList<PendingVideo> m_probeQueue;
    int m_nextBatch = 0;
    int m_batchAdded = 0;
    int m_batchSkipped = 0;
    bool m_savingFrame = false;
    bool m_steppingFrame = false;
    // The hidden file a frame is being written to, until it's renamed.
    QString m_framePart;
    QString m_status;
};
