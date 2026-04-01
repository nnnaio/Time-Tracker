#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSystemTrayIcon>
#include "AppMonitor.h"

class QTableWidget;
class QMenu;
class QComboBox;
class QLabel;
class QDateEdit;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void updateStatistics();
    void onComboBoxDateChanged();
    void onDateEditChanged(const QDate &date);
    void onTrayIconActivated(QSystemTrayIcon::ActivationReason reason);
    void showWindow();
    void hideWindow();
    void exitApplication();

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void createTrayIcon();
    void setupUI();
    void updateDateComboBox();
    void displayStatsForDate(const QDate &date);
    QString formatTime(qint64 seconds) const;

    AppMonitor *appMonitor = nullptr;
    QTableWidget *tableWidget = nullptr;
    QSystemTrayIcon *trayIcon = nullptr;
    QMenu *trayMenu = nullptr;

    QComboBox *dateComboBox = nullptr;
    QDateEdit *dateEdit = nullptr;
    QLabel *totalTimeLabel = nullptr;
    QLabel *selectedDateLabel = nullptr;

    bool updatingUI = false;
};

#endif
