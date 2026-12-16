#include "windowsfilepicker.h"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QInputDialog>
#include <QStandardPaths>
#include <QWindow>

WindowsFilePicker::~WindowsFilePicker() {
    delete m_dialog.data();
}

void WindowsFilePicker::present(QDialog *dialog) {
    m_dialog = dialog;
    if (auto *owner = QGuiApplication::focusWindow()) {
        dialog->winId();
        if (auto *window = dialog->windowHandle())
            window->setTransientParent(owner);
    }
    dialog->setWindowModality(Qt::ApplicationModal);
    // show() avoids an exec() nested loop and retains ApplicationModal here.
    dialog->show();
}

void WindowsFilePicker::openVideo() { choose(Action::OpenVideo); }
void WindowsFilePicker::openProject() { choose(Action::OpenProject); }
void WindowsFilePicker::saveProject(const QUrl &url) { choose(Action::SaveProject, url); }

void WindowsFilePicker::exportVideo(const QUrl &url, const QList<int> &heights) {
    if (m_dialog)
        return;
    if (heights.isEmpty()) {
        choose(Action::Export, url);
        return;
    }

    auto *quality = new QInputDialog;
    quality->setWindowTitle(tr("Export video"));
    quality->setLabelText(tr("Quality"));
    QStringList options{tr("Original")};
    for (auto height : heights)
        options.append(QStringLiteral("%1p").arg(height));
    quality->setComboBoxItems(options);
    quality->setComboBoxEditable(false);
    connect(quality, &QDialog::finished, this, [this, quality, url, heights, options](int result) {
        const auto index = options.indexOf(quality->textValue());
        m_dialog.clear();
        quality->deleteLater();
        if (result == QDialog::Accepted)
            choose(Action::Export, url, index > 0 ? heights.at(index - 1) : 0);
    });
    present(quality);
}

void WindowsFilePicker::choose(Action action, const QUrl &suggested, int height) {
    if (m_dialog)
        return;
    const bool save = action == Action::SaveProject || action == Action::Export;
    const bool project = action == Action::OpenProject || action == Action::SaveProject;
    const QString suffix = project ? QStringLiteral("omacut") : QStringLiteral("mp4");
    auto *dialog = new QFileDialog;
    dialog->setAcceptMode(save ? QFileDialog::AcceptSave : QFileDialog::AcceptOpen);
    dialog->setSupportedSchemes({QStringLiteral("file")});
    dialog->setFileMode(save ? QFileDialog::AnyFile : QFileDialog::ExistingFile);
    dialog->setWindowTitle(action == Action::SaveProject ? tr("Save Project")
                         : action == Action::OpenProject ? tr("Open Project")
                         : save ? tr("Save Video File") : tr("Open Video File"));
    if (project)
        dialog->setNameFilter(tr("QuickCut projects (*.omacut)"));
    else if (save)
        dialog->setNameFilter(tr("MP4 video (*.mp4)"));
    else
        dialog->setNameFilters({tr("Video files (*.mp4 *.m4v *.mov *.mkv *.webm *.avi *.ts *.mts *.m2ts *.mpg *.mpeg *.wmv *.flv *.3gp *.ogv)"), tr("All files (*)")});
    if (save)
        dialog->setDefaultSuffix(suffix);
    if (!suggested.isEmpty()) {
        const QFileInfo file(suggested.toLocalFile());
        dialog->setDirectory(file.absolutePath());
        dialog->selectFile(file.fileName());
    } else {
        dialog->setDirectory(m_lastFolder.isEmpty()
                             ? QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)
                             : m_lastFolder);
    }
    connect(dialog, &QDialog::finished, this, [this, dialog, action, height, save, suffix](int result) {
        const auto urls = dialog->selectedUrls();
        m_dialog.clear();
        dialog->deleteLater();
        if (result != QDialog::Accepted || urls.isEmpty())
            return;
        const auto url = urls.first();
        // Native confirmation covers the selected path, not a different
        // filename that the backend might generate by replacing a suffix.
        if (save && QFileInfo(url.toLocalFile()).suffix().compare(suffix, Qt::CaseInsensitive) != 0) {
            emit failed(tr("Choose a filename ending in .%1.").arg(suffix));
            return;
        }
        if (url.isLocalFile())
            m_lastFolder = QFileInfo(url.toLocalFile()).absolutePath();
        switch (action) {
        case Action::OpenVideo: emit openSelected(url); break;
        case Action::OpenProject: emit projectOpenSelected(url); break;
        case Action::SaveProject: emit projectSaveSelected(url); break;
        case Action::Export: emit exportSelected(url, height); break;
        }
    });
    present(dialog);
}
