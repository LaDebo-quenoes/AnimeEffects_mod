#ifndef GUI_TIMELINEDIAGNOSTICLOG_H
#define GUI_TIMELINEDIAGNOSTICLOG_H

#include <QJsonObject>
#include <QFile>
#include <QMutex>
#include <QString>

class QTreeWidgetItem;

namespace gui {

class TimeLineDiagnosticLog {
public:
    static bool isEnabled();
    static QString itemPath(const QTreeWidgetItem* aItem);
    static void record(const QString& aEvent, const QJsonObject& aDetails = QJsonObject());

private:
    TimeLineDiagnosticLog();
    void write(const QString& aEvent, const QJsonObject& aDetails);

    QFile mFile;
    QMutex mMutex;
};

} // namespace gui

#endif // GUI_TIMELINEDIAGNOSTICLOG_H
