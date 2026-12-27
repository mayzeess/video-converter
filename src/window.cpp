#include "window.h"

#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QStandardPaths>
#include <QStyle>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

namespace {
enum Column { File, Preset, Status, Progress };
enum Role { StateRole = Qt::UserRole, DetailRole };

class DropPanel final : public QFrame {
public:
    DropPanel() : logo_(":/app/logo.png")
    {
        setObjectName("drop");
        auto *row = new QHBoxLayout(this);
        row->setContentsMargins(26, 19, 26, 19);
        auto *actions = new QVBoxLayout;
        actions->setSpacing(13);
        auto *title = new QLabel(tr("Перетащите видео сюда"));
        title->setObjectName("dropTitle");
        actions->addWidget(title);
        auto *buttonRow = new QHBoxLayout;
        addButton = new QPushButton(tr("Выбрать файлы…"));
        addButton->setObjectName("primary");
        buttonRow->addWidget(addButton);
        auto *shortcut = new QLabel(QKeySequence(QKeySequence::Open).toString(QKeySequence::NativeText));
        shortcut->setObjectName("shortcut");
        buttonRow->addWidget(shortcut);
        buttonRow->addStretch();
        actions->addLayout(buttonRow);
        row->addLayout(actions);
        row->addStretch();
        setMinimumHeight(145);
    }

    QPushButton *addButton;

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QFrame::paintEvent(event);
        // The supplied square PNG has transparent margins around its horizontal artwork.
        const QRectF artwork(96, 238, 832, 548);
        QSizeF size = artwork.size();
        size.scale(qMin(width() * 0.34, 250.0), height() - 10.0, Qt::KeepAspectRatio);
        QRectF target(QPointF(width() - size.width() - 28, (height() - size.height()) / 2), size);
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        painter.drawPixmap(target, logo_, artwork);
    }
private:
    QPixmap logo_;
};

bool hasLocalFiles(const QMimeData *data)
{
    for (const auto &url : data->urls()) {
        if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile())
            return true;
    }
    return false;
}

QLabel *heading(const QString &text)
{
    auto *label = new QLabel(text);
    label->setObjectName("heading");
    return label;
}
}

Window::Window()
{
    setObjectName("mainWindow");
    setWindowTitle(tr("Видео для Nokia 206"));
    setAcceptDrops(true);
    resize(890, 640);
    setMinimumSize(680, 550);
    auto *page = new QVBoxLayout(this);
    page->setContentsMargins(26, 20, 26, 24);
    page->setSpacing(15);

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(windowTitle());
    title->setObjectName("title");
    header->addWidget(title, 1);
    auto *open = new QPushButton(tr("Открыть папку"));
    open->setToolTip(tr("Открыть папку для готовых видео"));
    header->addWidget(open);
    page->addLayout(header);
    connect(open, &QPushButton::clicked, this, [this] {
        if (!QDir().mkpath(directory_) || !QDesktopServices::openUrl(QUrl::fromLocalFile(directory_)))
            QMessageBox::warning(this, tr("Папка недоступна"), QDir::toNativeSeparators(directory_));
    });

    auto *drop = new DropPanel;
    dropArea_ = drop;
    page->addWidget(drop);
    auto *add = drop->addButton;
    connect(add, &QPushButton::clicked, this, [this] {
        addFiles(QFileDialog::getOpenFileNames(this, tr("Добавить видео"), {},
            tr("Видеофайлы (*.mp4 *.mkv *.mov *.avi *.webm *.3gp *.3g2 *.m4v *.mpg "
               "*.mpeg *.ts *.m2ts *.mts *.wmv *.flv *.vob *.ogv *.mxf);;Все файлы (*)")));
    });
    auto *openShortcut = new QShortcut(QKeySequence::Open, this);
    connect(openShortcut, &QShortcut::activated, add, &QPushButton::click);

    auto *settings = new QFrame;
    settings->setObjectName("settings");
    auto *grid = new QGridLayout(settings);
    grid->setContentsMargins(16, 13, 16, 14);
    grid->setHorizontalSpacing(14);
    grid->setVerticalSpacing(7);
    grid->addWidget(heading(tr("Разрешение")), 0, 0);
    grid->addWidget(heading(tr("Папка для готовых видео")), 0, 1, 1, 2);
    profile_ = new QComboBox;
    profile_->addItem(profileSpec(Profile::Reference).resolution(), int(Profile::Reference));
    profile_->addItem(profileSpec(Profile::Clear).resolution(), int(Profile::Clear));
    profile_->setAccessibleName(tr("Разрешение видео"));
    profile_->setMinimumWidth(132);
    QSettings preferences;
    profile_->setCurrentIndex(preferences.value("profile", 0).toInt() == int(Profile::Clear) ? 1 : 0);
    grid->addWidget(profile_, 1, 0);

    QString movies = QStandardPaths::writableLocation(QStandardPaths::MoviesLocation);
    if (movies.isEmpty())
        movies = QDir::homePath();
    directory_ = preferences.value("directory", QDir(movies).filePath("Nokia 206")).toString();
    folder_ = new QLineEdit(QDir::toNativeSeparators(directory_));
    folder_->setReadOnly(true);
    folder_->setAcceptDrops(false);
    folder_->setAccessibleName(tr("Папка для готовых видео"));
    folder_->setToolTip(folder_->text());
    folder_->setCursorPosition(0);
    grid->addWidget(folder_, 1, 1);
    auto *browse = new QPushButton(tr("Выбрать…"));
    grid->addWidget(browse, 1, 2);
    grid->setColumnStretch(1, 1);
    profileInfo_ = new QLabel;
    profileInfo_->setObjectName("muted");
    profileInfo_->setWordWrap(true);
    grid->addWidget(profileInfo_, 2, 0, 1, 3);
    page->addWidget(settings);
    connect(browse, &QPushButton::clicked, this, &Window::chooseDirectory);
    connect(profile_, qOverload<int>(&QComboBox::currentIndexChanged), this, [this] {
        QSettings().setValue("profile", int(selectedProfile()));
        showProfile();
    });
    showProfile();

    auto *queuePanel = new QFrame;
    queuePanel->setObjectName("queuePanel");
    auto *listLayout = new QVBoxLayout(queuePanel);
    listLayout->setContentsMargins(1, 1, 1, 8);
    listLayout->setSpacing(0);
    auto *listHeading = new QHBoxLayout;
    listHeading->setContentsMargins(15, 9, 12, 9);
    listHeading->setSpacing(10);
    auto *queueTitle = heading(tr("Очередь"));
    queueTitle->setObjectName("queueTitle");
    listHeading->addWidget(queueTitle);
    summary_ = new QLabel;
    summary_->setObjectName("muted");
    summary_->setWordWrap(true);
    listHeading->addWidget(summary_);
    listHeading->addStretch();
    clear_ = new QPushButton(tr("Очистить список"));
    cancel_ = new QPushButton(tr("Отменить очередь"));
    listHeading->addWidget(clear_);
    listHeading->addWidget(cancel_);
    listLayout->addLayout(listHeading);

    queue_ = new QTreeWidget;
    queue_->setHeaderLabels({tr("Файл"), tr("Разрешение"), tr("Состояние"), tr("Прогресс")});
    queue_->setAlternatingRowColors(true);
    queue_->setRootIsDecorated(false);
    queue_->setSelectionMode(QAbstractItemView::SingleSelection);
    queue_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    queue_->setAcceptDrops(false);
    queue_->viewport()->setAcceptDrops(false);
    queue_->setUniformRowHeights(true);
    queue_->setAllColumnsShowFocus(true);
    queue_->header()->setStretchLastSection(false);
    queue_->header()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    queue_->header()->setSectionResizeMode(File, QHeaderView::Stretch);
    queue_->setColumnWidth(Preset, 116);
    queue_->setColumnWidth(Status, 122);
    queue_->setColumnWidth(Progress, 100);
    listLayout->addWidget(queue_, 1);
    page->addWidget(queuePanel, 1);
    auto *emptyLayout = new QVBoxLayout(queue_->viewport());
    emptyQueue_ = new QLabel(tr("Очередь пуста"));
    emptyQueue_->setObjectName("muted");
    emptyQueue_->setAlignment(Qt::AlignCenter);
    emptyQueue_->setAttribute(Qt::WA_TransparentForMouseEvents);
    emptyLayout->addWidget(emptyQueue_);
    connect(queue_, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *item, int) {
        showDetail(item);
    });

    connect(cancel_, &QPushButton::clicked, &converter_, &Converter::cancelAll);
    connect(clear_, &QPushButton::clicked, this, [this] {
        if (converter_.busy())
            return;
        items_.clear();
        queue_->clear();
        done_ = failed_ = cancelled_ = 0;
        refreshFooter();
    });
    connect(&converter_, &Converter::changed, this, &Window::updateJob);
    connect(&converter_, &Converter::idle, this, &Window::refreshFooter);
    refreshFooter();

    add->setFocus(Qt::OtherFocusReason);
}

Profile Window::selectedProfile() const
{
    return static_cast<Profile>(profile_->currentData().toInt());
}

void Window::showProfile()
{
    const auto p = profileSpec(selectedProfile());
    profileInfo_->setText(tr("3GP · MPEG-4 Visual · %1 кадр/с · %2 кбит/с     /     AAC-LC · моно · 8 кГц · 12 кбит/с")
                          .arg(p.fps).arg(p.videoKbps));
}

void Window::chooseDirectory()
{
    const QString selected = QFileDialog::getExistingDirectory(this, tr("Папка для готовых видео"),
                                                               directory_);
    if (selected.isEmpty())
        return;
    directory_ = selected;
    folder_->setText(QDir::toNativeSeparators(selected));
    folder_->setToolTip(folder_->text());
    folder_->setCursorPosition(0);
    QSettings().setValue("directory", selected);
}

void Window::setDropHighlight(bool on)
{
    dropArea_->setProperty("hover", on);
    dropArea_->style()->unpolish(dropArea_);
    dropArea_->style()->polish(dropArea_);
    dropArea_->update();
}

void Window::dragEnterEvent(QDragEnterEvent *event)
{
    if (hasLocalFiles(event->mimeData())) {
        event->acceptProposedAction();
        setDropHighlight(true);
    }
}

void Window::dragLeaveEvent(QDragLeaveEvent *event)
{
    setDropHighlight(false);
    event->accept();
}

void Window::dropEvent(QDropEvent *event)
{
    setDropHighlight(false);
    QStringList paths;
    for (const auto &url : event->mimeData()->urls()) {
        if (url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile())
            paths << url.toLocalFile();
    }
    if (!paths.isEmpty()) {
        event->acceptProposedAction();
        addFiles(paths);
    }
}

void Window::addFiles(const QStringList &paths)
{
    for (const auto &path : paths) {
        const QFileInfo file(path);
        const Job job{nextId_++, file.absoluteFilePath(), directory_, selectedProfile()};
        auto *item = new QTreeWidgetItem(queue_);
        item->setText(File, file.fileName());
        item->setToolTip(File, QDir::toNativeSeparators(job.input));
        item->setText(Preset, profileSpec(job.profile).resolution());
        item->setToolTip(Preset, QDir::toNativeSeparators(job.directory));
        items_.insert(job.id, item);
        converter_.enqueue(job);
    }
}

void Window::updateJob(int id, JobState state, int percent, const QString &detail)
{
    auto *item = items_.value(id);
    if (!item)
        return;
    item->setData(Status, StateRole, int(state));
    item->setData(Status, DetailRole, detail);
    QString label;
    QColor color("#adb7cd");
    switch (state) {
    case JobState::Waiting: label = tr("Ожидает"); break;
    case JobState::Reading: label = tr("Чтение…"); break;
    case JobState::Encoding: label = tr("Конвертация"); color = QColor("#c2acff"); break;
    case JobState::Done: label = tr("Готово"); color = QColor("#83def5"); ++done_; break;
    case JobState::Failed: label = tr("Ошибка ⓘ"); color = QColor("#ffa5b4"); ++failed_; break;
    case JobState::Cancelled: label = tr("Отменено"); ++cancelled_; break;
    }
    item->setText(Status, label);
    item->setForeground(Status, color);
    item->setToolTip(Status, detail.toHtmlEscaped());
    if (state == JobState::Encoding || state == JobState::Reading) {
        auto *bar = qobject_cast<QProgressBar *>(queue_->itemWidget(item, Progress));
        if (!bar) {
            bar = new QProgressBar;
            queue_->setItemWidget(item, Progress, bar);
            queue_->scrollToItem(item);
        }
        bar->setRange(0, percent < 0 ? 0 : 100);
        if (percent >= 0)
            bar->setValue(percent);
    } else {
        if (auto *bar = queue_->itemWidget(item, Progress)) {
            bar->hide();
            queue_->removeItemWidget(item, Progress);
        }
        item->setText(Progress, state == JobState::Done ? "100 %" : QStringLiteral("—"));
        item->setTextAlignment(Progress, Qt::AlignCenter);
    }
    refreshFooter();
}

void Window::refreshFooter()
{
    const bool active = converter_.busy();
    clear_->setEnabled(!active && !items_.isEmpty());
    cancel_->setEnabled(active);
    QString summary = tr("Готово %1 из %2").arg(done_).arg(items_.size());
    if (failed_)
        summary += tr(" · Ошибок %1").arg(failed_);
    if (cancelled_)
        summary += tr(" · Отменено %1").arg(cancelled_);
    summary_->setText(summary);
    summary_->setVisible(!items_.isEmpty());
    emptyQueue_->setVisible(items_.isEmpty());
}

void Window::showDetail(QTreeWidgetItem *item)
{
    const auto state = static_cast<JobState>(item->data(Status, StateRole).toInt());
    const QString detail = item->data(Status, DetailRole).toString();
    if (state == JobState::Done) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(detail).absolutePath()));
    } else if (state == JobState::Failed) {
        QMessageBox message(QMessageBox::Warning, tr("Ошибка конвертации"),
                            item->text(File), QMessageBox::Ok, this);
        message.setTextFormat(Qt::PlainText);
        message.setInformativeText(detail);
        message.exec();
    }
}

void Window::closeEvent(QCloseEvent *event)
{
    if (converter_.busy()) {
        QMessageBox confirm(QMessageBox::Question, tr("Остановить конвертацию?"),
            tr("Закрыть окно и отменить оставшиеся файлы? Готовые видео сохранятся."),
            QMessageBox::NoButton, this);
        auto *stop = confirm.addButton(tr("Закрыть и отменить"), QMessageBox::DestructiveRole);
        auto *keep = confirm.addButton(tr("Продолжить работу"), QMessageBox::RejectRole);
        confirm.setDefaultButton(keep);
        confirm.exec();
        if (confirm.clickedButton() != stop) {
            event->ignore();
            return;
        }
    }
    converter_.cancelAll();
    event->accept();
}
