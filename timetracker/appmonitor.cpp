#include "AppMonitor.h"

#include <QCoreApplication>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>
#include <QTimer>
#include <QDebug>
#include <algorithm>

AppMonitor::AppMonitor(QObject *parent) : QObject(parent)
{
    QString appDataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir dir(appDataDir);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    dataFilePath = appDataDir + "/daily_app_usage.json";

    monitorTimer = new QTimer(this);
    connect(monitorTimer, &QTimer::timeout, this, &AppMonitor::checkActiveApplication);

    loadDataFromFile();
}

AppMonitor::~AppMonitor()
{
    saveDataToFile();
}

DayData& AppMonitor::getOrCreateDayData(const QDate &date)
{
    if (!dailyStats.contains(date)) {
        DayData newDay;
        newDay.date = date;
        dailyStats[date] = newDay;
    }
    return dailyStats[date];
}

void AppMonitor::startMonitoring(int intervalSeconds)
{
    monitorTimer->start(intervalSeconds * 1000);
}

void AppMonitor::stopMonitoring()
{
    monitorTimer->stop();
    saveDataToFile();
}

QString AppMonitor::getActiveApplicationName()
{
    HWND hwnd = GetForegroundWindow();
    if (hwnd == NULL) {
        return "Unknown";
    }

    DWORD processId;
    GetWindowThreadProcessId(hwnd, &processId);

    return getExecutableName(processId);
}

QString AppMonitor::getExecutableName(DWORD processId)
{
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, processId);
    if (hProcess == NULL) {
        return "Unknown";
    }

    WCHAR exePath[MAX_PATH];
    if (GetModuleFileNameEx(hProcess, NULL, exePath, MAX_PATH) == 0) {
        CloseHandle(hProcess);
        return "Unknown";
    }

    CloseHandle(hProcess);

    QString fullPath = QString::fromWCharArray(exePath);
    QFileInfo fileInfo(fullPath);
    return fileInfo.fileName();
}

void AppMonitor::switchApplication(const QString &newApp)
{
    QDateTime now = QDateTime::currentDateTime();
    QDate today = now.date();

    DayData& todayData = getOrCreateDayData(today);
    if (!currentApp.isEmpty() && todayData.applications.contains(currentApp)) {
        qint64 seconds = currentAppStartTime.secsTo(now);
        if (seconds > 0) {
            todayData.applications[currentApp].totalTime += seconds;
            todayData.totalUsageTime += seconds;
        }
    }

    currentApp = newApp;
    currentAppStartTime = now;

    if (!todayData.applications.contains(currentApp)) {
        DailyAppData data;
        data.name = currentApp;
        data.totalTime = 0;
        todayData.applications[currentApp] = data;
    }

    todayData.applications[currentApp].lastActive = now;

    emit statsUpdated();
}

void AppMonitor::checkActiveApplication()
{
    QString activeApp = getActiveApplicationName();

    if (activeApp != currentApp) {
        switchApplication(activeApp);

        static int saveCounter = 0;
        if (++saveCounter >= 12) { // 5 сек * 12 = 60 сек
            saveDataToFile();
            saveCounter = 0;
        }
    }
}

QVector<DailyAppData> AppMonitor::getDailyStats(const QDate &date)
{
    QVector<DailyAppData> result;

    if (dailyStats.contains(date)) {
        const DayData& dayData = dailyStats[date];

        for (auto it = dayData.applications.constBegin(); it != dayData.applications.constEnd(); ++it) {
            result.append(it.value());
        }

        std::sort(result.begin(), result.end(),
                  [](const DailyAppData &a, const DailyAppData &b) {
                      return a.totalTime > b.totalTime;
                  });
    }

    return result;
}

QVector<QDate> AppMonitor::getAvailableDates()
{
    QVector<QDate> dates;

    for (auto it = dailyStats.constBegin(); it != dailyStats.constEnd(); ++it) {
        dates.append(it.key());
    }

    std::sort(dates.begin(), dates.end(), std::greater<QDate>());

    return dates;
}

qint64 AppMonitor::getTotalTimeForDate(const QDate &date)
{
    if (dailyStats.contains(date)) {
        return dailyStats[date].totalUsageTime;
    }
    return 0;
}

void AppMonitor::saveDataToFile()
{
    QJsonObject root;
    root["lastUpdate"] = QDateTime::currentDateTime().toString(Qt::ISODate);

    QJsonArray daysArray;

    for (auto dayIt = dailyStats.constBegin(); dayIt != dailyStats.constEnd(); ++dayIt) {
        QJsonObject dayObj;
        dayObj["date"] = dayIt.key().toString(Qt::ISODate);
        dayObj["totalUsageTime"] = static_cast<qint64>(dayIt.value().totalUsageTime);

        QJsonArray appsArray;
        const QMap<QString, DailyAppData>& apps = dayIt.value().applications;

        for (auto appIt = apps.constBegin(); appIt != apps.constEnd(); ++appIt) {
            QJsonObject appObj;
            appObj["name"] = appIt.key();
            appObj["totalTime"] = static_cast<qint64>(appIt.value().totalTime);
            appObj["lastActive"] = appIt.value().lastActive.toString(Qt::ISODate);
            appsArray.append(appObj);
        }

        dayObj["applications"] = appsArray;
        daysArray.append(dayObj);
    }

    root["days"] = daysArray;

    QJsonDocument doc(root);
    QFile file(dataFilePath);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(doc.toJson());
        file.close();
        qDebug() << "Data saved to" << dataFilePath;
    }
}

void AppMonitor::loadDataFromFile()
{
    QFile file(dataFilePath);
    if (!file.exists()) {
        return;
    }

    if (file.open(QIODevice::ReadOnly)) {
        QByteArray data = file.readAll();
        file.close();

        QJsonDocument doc = QJsonDocument::fromJson(data);

        if (doc.isNull() || !doc.isObject()) {
            qDebug() << "Failed to parse JSON file";
            return;
        }

        QJsonObject root = doc.object();
        QJsonArray daysArray = root["days"].toArray();

        for (const auto &dayValue : daysArray) {
            QJsonObject dayObj = dayValue.toObject();
            QDate date = QDate::fromString(dayObj["date"].toString(), Qt::ISODate);

            if (date.isValid()) {
                DayData dayData;
                dayData.date = date;
                dayData.totalUsageTime = dayObj["totalUsageTime"].toInt();

                QJsonArray appsArray = dayObj["applications"].toArray();
                for (const auto &appValue : appsArray) {
                    QJsonObject appObj = appValue.toObject();

                    DailyAppData appData;
                    appData.name = appObj["name"].toString();
                    appData.totalTime = appObj["totalTime"].toInt();
                    appData.lastActive = QDateTime::fromString(appObj["lastActive"].toString(), Qt::ISODate);

                    dayData.applications[appData.name] = appData;
                }

                dailyStats[date] = dayData;
            }
        }

        qDebug() << "Loaded data for" << dailyStats.size() << "days";
    }
}
