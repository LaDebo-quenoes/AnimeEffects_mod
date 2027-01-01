#include "gui/TimeLineDiagnosticLog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QJsonDocument>
#include <QTreeWidgetItem>
#include <QDebug>
#include <QMutexLocker>
#include <QStringList>

namespace gui {

namespace {

bool diagnosticsRequested() {
    const QByteArray environmentValue = qgetenv("ANIMEEFFECTS_TIMELINE_DIAGNOSTICS").trimmed().toLower();
    return environmentValue == "1" || environmentValue == "true" ||
        QCoreApplication::arguments().contains(QStringLiteral("--timeline-diagnostics"));
}

} // namespace

TimeLineDiagnosticLog::TimeLineDiagnosticLog(): mFile(), mMutex() {
    const QString appDirectory = QCoreApplication::applicationDirPath();
    const QString logDirectory = QDir(appDirectory).filePath(QStringLiteral("timeline-diagnostics"));
    if (!QDir().mkpath(logDirectory)) {
        qWarning() << "Timeline diagnostics could not create log directory:" << logDirectory;
        return;
    }

    const QString fileName = QStringLiteral("Timeline-%1-%2.jsonl")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")))
        .arg(QCoreApplication::applicationPid());
    mFile.setFileName(QDir(logDirectory).filePath(fileName));
    if (!mFile.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        qWarning() << "Timeline diagnostics could not open log file:" << mFile.fileName() << mFile.errorString();
        return;
    }

    QJsonObject details;
    details.insert(QStringLiteral("logFile"), mFile.fileName());
    details.insert(QStringLiteral("applicationFile"), QCoreApplication::applicationFilePath());
    details.insert(QStringLiteral("commandLine"), QCoreApplication::arguments().join(QLatin1Char(' ')));
    write(QStringLiteral("diagnostics.start"), details);
}

bool TimeLineDiagnosticLog::isEnabled() {
    static const bool enabled = diagnosticsRequested();
    return enabled;
}

QString TimeLineDiagnosticLog::itemPath(const QTreeWidgetItem* aItem) {
    QStringList names;
    for (const QTreeWidgetItem* item = aItem; item; item = item->parent())
        names.prepend(item->text(0));
    return names.join(QLatin1Char('/'));
}

void TimeLineDiagnosticLog::record(const QString& aEvent, const QJsonObject& aDetails) {
    if (isEnabled()) {
        static TimeLineDiagnosticLog instance;
        instance.write(aEvent, aDetails);
    }
}

void TimeLineDiagnosticLog::write(const QString& aEvent, const QJsonObject& aDetails) {
    QMutexLocker lock(&mMutex);
    if (!mFile.isOpen())
        return;

    QJsonObject entry;
    entry.insert(QStringLiteral("timestamp"), QDateTime::currentDateTime().toString(Qt::ISODateWithMs));
    entry.insert(QStringLiteral("event"), aEvent);
    entry.insert(QStringLiteral("details"), aDetails);
    const QByteArray line = QJsonDocument(entry).toJson(QJsonDocument::Compact) + '\n';
    if (mFile.write(line) != line.size()) {
        qWarning() << "Timeline diagnostics failed to write log file:" << mFile.fileName() << mFile.errorString();
        return;
    }
    if (!mFile.flush())
        qWarning() << "Timeline diagnostics could not flush log file:" << mFile.fileName() << mFile.errorString();
}

} // namespace gui
