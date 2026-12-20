#include "downloadscoremodel.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

#include "translation.h"
#include "log.h"

using namespace mu::appshell;

namespace {
struct TypeInfo {
    QString cliType;
    QStringList filters;
};

const QHash<QString, TypeInfo> s_types = {
    { "midi", { "midi", { "*.mid", "*.midi" } } },
    { "mp3",  { "mp3",  { "*.mp3" } } },
    { "pdf",  { "pdf",  { "*.pdf" } } },
};

//! NOTE dl-librescore uses an ora spinner and emoji markers even when piped;
//! strip ANSI escapes so the log stays readable
QString stripAnsi(QString line)
{
    static const QRegularExpression ansiRe("\\x1b\\[[0-9;?]*[A-Za-z]");
    return line.remove(ansiRe).trimmed();
}
}

DownloadScoreModel::DownloadScoreModel(QObject* parent)
    : QObject(parent)
{
}

DownloadScoreModel::~DownloadScoreModel()
{
    if (m_process) {
        m_process->disconnect(this);
        m_process->kill();
        m_process->waitForFinished(3000);
    }
}

bool DownloadScoreModel::running() const
{
    return m_running;
}

QString DownloadScoreModel::statusText() const
{
    return m_statusText;
}

QString DownloadScoreModel::logText() const
{
    return m_logText;
}

QString DownloadScoreModel::findTool() const
{
    QString found = QStandardPaths::findExecutable("dl-librescore");
    if (!found.isEmpty()) {
        return found;
    }

    const QStringList candidates = {
        QDir::homePath() + "/.local/bin/dl-librescore",
        "/usr/local/bin/dl-librescore",
        "/usr/bin/dl-librescore",
    };

    for (const QString& candidate : candidates) {
        if (QFileInfo::exists(candidate)) {
            return candidate;
        }
    }

    return QString();
}

QStringList DownloadScoreModel::freshFiles() const
{
    const TypeInfo type = s_types.value(m_type);
    if (type.filters.isEmpty()) {
        return {};
    }

    QDir dir(m_outputDir);
    QStringList fresh;
    for (const QString& name : dir.entryList(type.filters, QDir::Files, QDir::Name)) {
        //! NOTE The CLI exits with code 0 even on failure, so a *new* file in
        //! the output dir is the only trustworthy success signal; a 2 second
        //! tolerance covers same-name overwrites
        if (QFileInfo(dir.absoluteFilePath(name)).lastModified() >= m_startedAt.addSecs(-2)) {
            fresh << name;
        }
    }
    return fresh;
}

void DownloadScoreModel::appendLog(const QString& line)
{
    m_lastLine = line;
    m_logText += line + "\n";
    emit logTextChanged();
}

void DownloadScoreModel::finish(bool ok, const QString& message, const QString& filePath)
{
    if (m_process) {
        m_process->disconnect(this);
        if (m_process->state() != QProcess::NotRunning) {
            m_process->kill();
        }
        m_process->deleteLater();
        m_process = nullptr;
    }

    m_running = false;
    emit runningChanged();

    m_statusText = message;
    emit statusTextChanged();

    emit downloadFinished(ok, message, filePath);
}

void DownloadScoreModel::start(const QString& url, const QString& type)
{
    if (m_running) {
        return;
    }

    const QString trimmedUrl = url.trimmed();
    if (trimmedUrl.isEmpty()) {
        emit downloadFinished(false, muse::qtrc("appshell/download", "Please paste a score URL first."), QString());
        return;
    }

    if (!s_types.contains(type)) {
        emit downloadFinished(false, muse::qtrc("appshell/download", "Unknown file type."), QString());
        return;
    }

    const QString tool = findTool();
    if (tool.isEmpty()) {
        emit downloadFinished(false,
                              muse::qtrc("appshell/download",
                                         "dl-librescore was not found. Install it with: npm install -g dl-librescore"),
                              QString());
        return;
    }

    m_type = type;
    m_outputDir = globalConfiguration()->downloadsPath().toQString() + "/Notera";
    QDir().mkpath(m_outputDir);
    m_startedAt = QDateTime::currentDateTime();

    m_logText.clear();
    m_lastLine.clear();
    m_statusText = muse::qtrc("appshell/download", "Downloading %1…").arg(type.toUpper());
    emit logTextChanged();
    emit statusTextChanged();

    m_running = true;
    emit runningChanged();

    m_process = new QProcess(this);
    m_process->setWorkingDirectory(m_outputDir);
    m_process->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_process, &QProcess::readyRead, this, [this]() {
        const QString data = QString::fromUtf8(m_process->readAll());
        for (const QString& raw : data.split('\n')) {
            const QString line = stripAnsi(raw);
            if (!line.isEmpty()) {
                appendLog(line);
            }
        }
    });

    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart) {
            return;
        }
        finish(false,
               muse::qtrc("appshell/download", "Could not start dl-librescore: %1").arg(m_process->errorString()),
               QString());
    });

    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
        const QStringList downloaded = freshFiles();
        if (!downloaded.isEmpty()) {
            finish(true,
                   muse::qtrc("appshell/download", "Downloaded %1").arg(downloaded.first()),
                   m_outputDir + "/" + downloaded.first());
            return;
        }

        if (exitStatus != QProcess::NormalExit) {
            finish(false, muse::qtrc("appshell/download", "Download was interrupted."), QString());
            return;
        }

        //! NOTE The CLI returns exit code 0 even when it fails, so report the
        //! last output line (e.g. "Score not found") instead of the code
        QString reason = m_lastLine.isEmpty()
                         ? muse::qtrc("appshell/download", "Download failed (exit code %1)").arg(exitCode)
                         : m_lastLine;
        finish(false, reason, QString());
    });

    const QStringList args {
        "-i", trimmedUrl,
        "-t", s_types.value(type).cliType,
        "-o", m_outputDir,
    };

    appendLog(muse::qtrc("appshell/download", "$ dl-librescore %1").arg(args.join(' ')));
    m_process->start(tool, args);
}

void DownloadScoreModel::cancel()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        //! NOTE The finished handler runs with CrashExit and reports "interrupted"
        m_process->kill();
    }
}
