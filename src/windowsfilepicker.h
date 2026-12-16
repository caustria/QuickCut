#pragma once

#include "filepicker.h"
#include <QDialog>
#include <QPointer>

class WindowsFilePicker final : public FilePicker {
    Q_OBJECT
public:
    using FilePicker::FilePicker;
    ~WindowsFilePicker() override;
    bool pending() const override { return !m_dialog.isNull(); }
    void openVideo() override;
    void openProject() override;
    void saveProject(const QUrl &suggestedUrl) override;
    void exportVideo(const QUrl &suggestedUrl, const QList<int> &scaleHeights, int selectedHeight) override;

private:
    enum class Action { OpenVideo, OpenProject, SaveProject, Export };
    void choose(Action action, const QUrl &suggested = {}, int height = 0);
    void present(QDialog *dialog);
    QPointer<QDialog> m_dialog;
    QString m_lastFolder;
};
