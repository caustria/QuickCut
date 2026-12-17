#pragma once

#include <QByteArray>
#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QTimer>

// Follows the Omarchy accent (or, on Windows, the system accent) live, hands
// QML a readable color to put on it, and tracks Hyprland's window rounding as
// radius.
class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString accent READ accent NOTIFY changed)
    Q_PROPERTY(QString accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)

public:
    // With no directory the app's own theme source is used: the Windows accent
    // on Windows, Omarchy's current theme elsewhere. A directory always means
    // an Omarchy state directory, which is how the tests drive it.
    explicit Theme(const QString &currentDirectory = {}, QObject *parent = nullptr, const QString &hyprctl = {});
    ~Theme() override;

    QString accent() const { return m_accent; }
    QString accentForeground() const;
    int radius() const { return m_radius; }

    static QString defaultAccent();
    static QString readAccent(const QString &path);
    // The dark-theme accent from a Windows AccentPalette registry value, or an
    // empty string when the value is too short to hold it.
    static QString accentFromWindowsPalette(const QByteArray &palette);

signals:
    void changed();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void reload();
    void refreshRounding();

    QString m_directory;
    bool m_system = false;
    QString m_accent = defaultAccent();
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll, m_roundingTimeout;
};
