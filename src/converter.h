#pragma once

#include "profile.h"
#include <QProcess>
#include <QQueue>
#include <QTemporaryDir>
#include <memory>
#include <optional>

struct Job {
    int id;
    QString input;
    QString directory;
    Profile profile;
};

enum class JobState { Waiting, Reading, Encoding, Done, Failed, Cancelled };

class Converter final : public QObject {
    Q_OBJECT
public:
    explicit Converter(QObject *parent = nullptr);
    ~Converter() override;
    void enqueue(const Job &job);
    void cancelAll();
    bool busy() const;

signals:
    void changed(int id, JobState state, int percent, const QString &detail);
    void idle();

private:
    enum class Stage { Probe, Encode };
    void startNext();
    void launch(Stage stage, const QString &program, const QStringList &arguments);
    void readOutput();
    void readErrors();
    void processDone(int code, QProcess::ExitStatus exit);
    void startEncoding();
    void publish();
    void finish(JobState state, const QString &detail = {});
    void releaseProcess();

    QQueue<Job> queue_;
    std::optional<Job> current_;
    QProcess *process_ = nullptr;
    Stage stage_ = Stage::Probe;
    std::unique_ptr<QTemporaryDir> temporary_;
    QByteArray output_;
    QByteArray errors_;
    QString ffmpeg_;
    double duration_ = 0;
    int lastPercent_ = -1;
    bool cancelled_ = false;
};
