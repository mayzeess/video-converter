#include "converter.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QTimer>
#include <cmath>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

namespace {
QString findTool(QString name)
{
#ifdef Q_OS_WIN
    name += ".exe";
#endif
    const QDir app(QCoreApplication::applicationDirPath());
    for (const QString &path : {app.filePath("tools/" + name), app.filePath(name)}) {
        if (QFileInfo(path).isFile())
            return path;
    }
    return QStandardPaths::findExecutable(name);
}
}

Converter::Converter(QObject *parent) : QObject(parent) {}

Converter::~Converter()
{
    if (process_) {
        disconnect(process_, nullptr, this, nullptr);
        process_->kill();
        process_->waitForFinished(-1);
    }
}

bool Converter::busy() const
{
    return current_.has_value() || !queue_.isEmpty();
}

void Converter::enqueue(const Job &job)
{
    queue_.enqueue(job);
    emit changed(job.id, JobState::Waiting, 0, {});
    if (!current_ && queue_.size() == 1)
        QTimer::singleShot(0, this, &Converter::startNext);
}

void Converter::cancelAll()
{
    while (!queue_.isEmpty())
        emit changed(queue_.dequeue().id, JobState::Cancelled, 0, {});
    if (current_) {
        cancelled_ = true;
        if (process_)
            process_->kill();
    } else {
        emit idle();
    }
}

void Converter::startNext()
{
    if (current_)
        return;
    if (queue_.isEmpty()) {
        emit idle();
        return;
    }
    current_ = queue_.dequeue();
    cancelled_ = false;
    lastPercent_ = -1;
    duration_ = 0;
    const QString probe = findTool("ffprobe");
    ffmpeg_ = findTool("ffmpeg");
    if (probe.isEmpty() || ffmpeg_.isEmpty()) {
        finish(JobState::Failed, tr("Для конвертации нужны ffmpeg.exe и ffprobe.exe. "
               "Скопируйте папку tools из архива проекта рядом с приложением."));
        return;
    }
    if (!QFileInfo(current_->input).isFile()) {
        finish(JobState::Failed, tr("Исходный файл перемещён или удалён."));
        return;
    }
    emit changed(current_->id, JobState::Reading, -1, {});
    launch(Stage::Probe, probe, {"-v", "error", "-select_streams", "V:0", "-show_entries",
        "stream=index,duration:format=duration", "-of", "json", "-i", current_->input});
}

void Converter::launch(Stage stage, const QString &program, const QStringList &arguments)
{
    stage_ = stage;
    output_.clear();
    errors_.clear();
    process_ = new QProcess(this);
    connect(process_, &QProcess::readyReadStandardOutput, this, &Converter::readOutput);
    connect(process_, &QProcess::readyReadStandardError, this, &Converter::readErrors);
    connect(process_, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this, &Converter::processDone);
    connect(process_, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            const QString reason = tr("Не удалось запустить %1. %2")
                .arg(QFileInfo(process_->program()).fileName(), process_->errorString());
            finish(cancelled_ ? JobState::Cancelled : JobState::Failed, reason);
        }
    });
    process_->start(program, arguments, QIODevice::ReadOnly);
}

void Converter::readOutput()
{
    output_ += process_->readAllStandardOutput();
    if (stage_ == Stage::Probe)
        return;
    for (;;) {
        const auto newline = output_.indexOf('\n');
        if (newline < 0)
            break;
        const QByteArray line = output_.left(newline).trimmed();
        output_.remove(0, newline + 1);
        // Both FFmpeg fields use microseconds, including the historical out_time_ms.
        if (duration_ <= 0 || !(line.startsWith("out_time_us=") || line.startsWith("out_time_ms=")))
            continue;
        bool ok = false;
        const auto micros = line.mid(line.indexOf('=') + 1).toLongLong(&ok);
        if (!ok)
            continue;
        const int percent = int(qBound(0.0, micros / 10000.0 / duration_, 99.0));
        if (percent > lastPercent_) {
            lastPercent_ = percent;
            emit changed(current_->id, JobState::Encoding, percent, {});
        }
    }
}

void Converter::readErrors()
{
    errors_ = (errors_ + process_->readAllStandardError()).right(8192);
}

void Converter::releaseProcess()
{
    if (!process_)
        return;
    disconnect(process_, nullptr, this, nullptr);
    process_->deleteLater();
    process_ = nullptr;
}

void Converter::processDone(int code, QProcess::ExitStatus exit)
{
    readOutput();
    readErrors();
    releaseProcess();
    if (cancelled_) {
        finish(JobState::Cancelled);
    } else if (exit != QProcess::NormalExit || code != 0) {
        QString detail = QString::fromUtf8(errors_).trimmed();
        if (detail.isEmpty())
            detail = tr("Процесс завершился с кодом %1.").arg(code);
        finish(JobState::Failed, detail);
    } else if (stage_ == Stage::Probe) {
        startEncoding();
    } else {
        publish();
    }
}

void Converter::startEncoding()
{
    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(output_, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        finish(JobState::Failed, tr("Не удалось прочитать ответ ffprobe."));
        return;
    }
    const auto streams = doc.object().value("streams").toArray();
    if (streams.isEmpty()) {
        finish(JobState::Failed, tr("В файле нет видеодорожки."));
        return;
    }
    duration_ = doc.object().value("format").toObject().value("duration").toVariant().toDouble();
    if (!(duration_ > 0) || !std::isfinite(duration_))
        duration_ = streams.first().toObject().value("duration").toVariant().toDouble();
    if (!std::isfinite(duration_))
        duration_ = 0;
    QDir directory(current_->directory);
    if (!directory.exists() && !QDir().mkpath(directory.absolutePath())) {
        finish(JobState::Failed, tr("Не удалось создать папку для результата.\n%1")
               .arg(QDir::toNativeSeparators(directory.absolutePath())));
        return;
    }
    temporary_ = std::make_unique<QTemporaryDir>(directory.filePath(".nokia206-XXXXXX"));
    if (!temporary_->isValid()) {
        finish(JobState::Failed, tr("Не удалось записать в выбранную папку.\n%1")
               .arg(temporary_->errorString()));
        return;
    }
    const QString output = temporary_->filePath("video.part");
    lastPercent_ = duration_ > 0 ? 0 : -1;
    emit changed(current_->id, JobState::Encoding, lastPercent_, {});
    launch(Stage::Encode, ffmpeg_, encodingArguments(current_->profile, current_->input, output));
}

void Converter::publish()
{
    const QString from = temporary_->filePath("video.part");
    if (QFileInfo(from).size() <= 0) {
        finish(JobState::Failed, tr("FFmpeg не записал видео."));
        return;
    }
    const QDir directory(current_->directory);
    QString base = QFileInfo(current_->input).completeBaseName();
    if (base.isEmpty())
        base = "video";
    for (int n = 1; ; ++n) {
        const QString suffix = n == 1 ? QString() : QStringLiteral(" (%1)").arg(n);
        const QString to = directory.filePath(base + suffix + ".3gp");
        if (QFileInfo::exists(to))
            continue;
        // Publish on the same volume without replacing another instance's result.
#ifdef Q_OS_WIN
        const auto src = QDir::toNativeSeparators(from).toStdWString();
        const auto dst = QDir::toNativeSeparators(to).toStdWString();
        if (!MoveFileExW(src.c_str(), dst.c_str(), 0)) {
            const auto code = GetLastError();
            if (code == ERROR_ALREADY_EXISTS || code == ERROR_FILE_EXISTS)
                continue;
            finish(JobState::Failed, tr("Не удалось сохранить %1. Код Windows %2.")
                .arg(QDir::toNativeSeparators(to)).arg(code));
            return;
        }
#else
        if (!QFile::rename(from, to)) {
            if (QFileInfo::exists(to))
                continue;
            finish(JobState::Failed, tr("Не удалось сохранить %1.").arg(to));
            return;
        }
#endif
        finish(JobState::Done, to);
        return;
    }
}

void Converter::finish(JobState state, const QString &detail)
{
    const int id = current_->id;
    releaseProcess();
    temporary_.reset();
    current_.reset();
    emit changed(id, state, state == JobState::Done ? 100 : 0, detail);
    QTimer::singleShot(0, this, &Converter::startNext);
}
