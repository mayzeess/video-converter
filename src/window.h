#pragma once

#include "converter.h"
#include <QHash>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;

class Window final : public QWidget {
    Q_OBJECT
public:
    Window();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    void addFiles(const QStringList &paths);
    void chooseDirectory();
    void showProfile();
    void setDropHighlight(bool on);
    void updateJob(int id, JobState state, int percent, const QString &detail);
    void refreshFooter();
    void showDetail(QTreeWidgetItem *item);
    Profile selectedProfile() const;

    Converter converter_;
    QString directory_;
    int nextId_ = 0;
    QHash<int, QTreeWidgetItem *> items_;
    QComboBox *profile_;
    QLabel *profileInfo_;
    QLineEdit *folder_;
    QWidget *dropArea_;
    QTreeWidget *queue_;
    QLabel *emptyQueue_;
    QLabel *summary_;
    QPushButton *cancel_;
    QPushButton *clear_;
    int done_ = 0;
    int failed_ = 0;
    int cancelled_ = 0;
};
