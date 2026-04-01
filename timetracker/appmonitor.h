#ifndef APPMONITOR_H
#define APPMONITOR_H

#include <QObject>
#include <QString>
#include <QMap>
#include <QDate>
#include <QDateTime>
#include <QVector>

#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>

class QTimer;

struct DailyAppData {
    QString name;
    qint64 totalTime = 0;
    QDateTime lastActive;
};

struct DayData {
    QDate date;
    QMap<QString, DailyAppData> applications;
    qint64 totalUsageTime = 0;
};

class AppMonitor : public QObject
{
    Q_OBJECT

public:
    explicit AppMonitor(QObject *parent = nullptr);
    ~AppMonitor();

    void startMonitoring(int intervalSeconds = 5);
    void stopMonitoring();

    QVector<DailyAppData> getDailyStats(const QDate &date);
    QVector<QDate> getAvailableDates();
    qint64 getTotalTimeForDate(const QDate &date);

signals:
    void statsUpdated();

private slots:
    void checkActiveApplication();

private:
    QString getActiveApplicationName();
    QString getExecutableName(DWORD processId);
    void switchApplication(const QString &newApp);
    void saveDataToFile();
    void loadDataFromFile();
    DayData& getOrCreateDayData(const QDate &date);

    QTimer *monitorTimer = nullptr;
    QString currentApp;
    QDateTime currentAppStartTime;

    QMap<QDate, DayData> dailyStats;
    QString dataFilePath;
};

#endif
