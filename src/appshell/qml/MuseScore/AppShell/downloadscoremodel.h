#pragma once

#include <QDateTime>
#include <QObject>
#include <QStringList>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "global/iglobalconfiguration.h"

class QProcess;

namespace mu::appshell {
//! NOTE Drives the external dl-librescore CLI: takes a MuseScore.com URL,
//! downloads the chosen file type into the user's downloads folder and
//! reports the resulting file path (which the dialog hands back to the
//! controller, so the score can be opened in the editor)
class DownloadScoreModel : public QObject
{
    Q_OBJECT

    QML_ELEMENT

    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString logText READ logText NOTIFY logTextChanged)

public:
    explicit DownloadScoreModel(QObject* parent = nullptr);
    ~DownloadScoreModel() override;

    Q_INVOKABLE void start(const QString& url, const QString& type);
    Q_INVOKABLE void cancel();

    bool running() const;
    QString statusText() const;
    QString logText() const;

signals:
    void runningChanged();
    void statusTextChanged();
    void logTextChanged();

    void downloadFinished(bool ok, const QString& message, const QString& filePath);

private:
    void appendLog(const QString& line);
    void finish(bool ok, const QString& message, const QString& filePath);
    QString findTool() const;
    QStringList freshFiles() const;

    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;

    QProcess* m_process = nullptr;
    bool m_running = false;
    QString m_statusText;
    QString m_logText;
    QString m_lastLine;
    QString m_outputDir;
    QString m_type;
    QDateTime m_startedAt;
};
}
