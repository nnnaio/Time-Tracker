#include "MainWindow.h"
#include "AppMonitor.h"

#include <QTableWidget>
#include <QMenu>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QHeaderView>
#include <QTimer>
#include <QCloseEvent>
#include <QAction>
#include <QComboBox>
#include <QDateEdit>
#include <QMessageBox>
#include <QGroupBox>
#include <QFormLayout>
#include <QDebug>
#include <QStatusBar>
#include <QApplication>
#include <QStyle>
#include <QPainter>
#include <QFont>
#include <QPixmap>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , updatingUI(false)
{

    setWindowTitle("App Usage Monitor - Daily Statistics");
    resize(900, 600);

    appMonitor = new AppMonitor(this);
    appMonitor->startMonitoring(5);

    setupUI();

    createTrayIcon();

    QTimer *updateTimer = new QTimer(this);
    connect(updateTimer, &QTimer::timeout, this, &MainWindow::updateStatistics);
    updateTimer->start(1000);

    connect(appMonitor, &AppMonitor::statsUpdated, this, &MainWindow::updateStatistics);

    displayStatsForDate(QDate::currentDate());
}

MainWindow::~MainWindow()
{
    if (appMonitor) {
        appMonitor->stopMonitoring();
    }
}

void MainWindow::setupUI()
{
    QWidget *centralWidget = new QWidget(this);
    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);

    QLabel *titleLabel = new QLabel("Daily Application Usage Statistics", this);
    titleLabel->setStyleSheet("font-size: 16px; font-weight: bold; margin: 10px;");
    titleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(titleLabel);

    QGroupBox *dateGroup = new QGroupBox("Select Date", this);
    QHBoxLayout *dateLayout = new QHBoxLayout(dateGroup);

    dateComboBox = new QComboBox(this);
    dateComboBox->setMinimumWidth(200);
    connect(dateComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onComboBoxDateChanged);

    dateEdit = new QDateEdit(this);
    dateEdit->setCalendarPopup(true);
    dateEdit->setDate(QDate::currentDate());
    dateEdit->setDisplayFormat("dd.MM.yyyy");
    connect(dateEdit, &QDateEdit::dateChanged, this, &MainWindow::onDateEditChanged);

    selectedDateLabel = new QLabel(this);
    selectedDateLabel->setStyleSheet("font-weight: bold;");

    dateLayout->addWidget(new QLabel("Available dates:", this));
    dateLayout->addWidget(dateComboBox);
    dateLayout->addWidget(new QLabel("Or select:", this));
    dateLayout->addWidget(dateEdit);
    dateLayout->addWidget(selectedDateLabel);
    dateLayout->addStretch();

    mainLayout->addWidget(dateGroup);

    totalTimeLabel = new QLabel(this);
    totalTimeLabel->setStyleSheet("font-size: 14px; font-weight: bold; color: #2c3e50;");
    totalTimeLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(totalTimeLabel);

    tableWidget = new QTableWidget(this);
    tableWidget->setColumnCount(3);
    tableWidget->setHorizontalHeaderLabels({"Application", "Total Time", "Last Active"});
    tableWidget->horizontalHeader()->setStretchLastSection(true);
    tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableWidget->setAlternatingRowColors(true);
    mainLayout->addWidget(tableWidget);

    QHBoxLayout *buttonLayout = new QHBoxLayout();

    QPushButton *refreshButton = new QPushButton("Refresh", this);
    connect(refreshButton, &QPushButton::clicked, this, [this]() {
        updateDateComboBox();
        displayStatsForDate(dateEdit->date());
    });

    QPushButton *todayButton = new QPushButton("Today", this);
    connect(todayButton, &QPushButton::clicked, this, [this]() {
        QDate today = QDate::currentDate();
        dateEdit->setDate(today);
        displayStatsForDate(today);
    });

    QPushButton *hideButton = new QPushButton("Hide to Tray", this);
    connect(hideButton, &QPushButton::clicked, this, &MainWindow::hideWindow);

    QPushButton *exitButton = new QPushButton("Exit", this);
    connect(exitButton, &QPushButton::clicked, this, &MainWindow::exitApplication);

    buttonLayout->addWidget(refreshButton);
    buttonLayout->addWidget(todayButton);
    buttonLayout->addWidget(hideButton);
    buttonLayout->addWidget(exitButton);
    mainLayout->addLayout(buttonLayout);

    setCentralWidget(centralWidget);

    updateDateComboBox();
}

void MainWindow::createTrayIcon()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        qDebug() << "System tray is not available!";
        return;
    }

    if (!QSystemTrayIcon::supportsMessages()) {
        qDebug() << "System tray doesn't support messages";
    }

    trayIcon = new QSystemTrayIcon(this);

    QIcon icon;

    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::blue);

    QPainter painter(&pixmap);
    painter.setPen(Qt::white);
    painter.setFont(QFont("Arial", 16));
    painter.drawText(pixmap.rect(), Qt::AlignCenter, "A");

    icon = QIcon(pixmap);

    if (icon.isNull()) {
        if (qApp) {
            icon = qApp->style()->standardIcon(QStyle::SP_ComputerIcon);
        } else {
            QPixmap fallbackPixmap(32, 32);
            fallbackPixmap.fill(Qt::red);
            QPainter painter2(&fallbackPixmap);
            painter2.setPen(Qt::white);
            painter2.setFont(QFont("Arial", 14));
            painter2.drawText(fallbackPixmap.rect(), Qt::AlignCenter, "M");
            icon = QIcon(fallbackPixmap);
        }
    }

    trayIcon->setIcon(icon);
    trayIcon->setToolTip("App Usage Monitor\nDouble-click to show/hide");

    trayMenu = new QMenu(this);

    QAction *showAction = trayMenu->addAction("Show Window");
    connect(showAction, &QAction::triggered, this, &MainWindow::showWindow);

    trayMenu->addSeparator();

    QAction *exitAction = trayMenu->addAction("Exit");
    connect(exitAction, &QAction::triggered, this, &MainWindow::exitApplication);

    trayIcon->setContextMenu(trayMenu);

    connect(trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::onTrayIconActivated);

    if (!trayIcon->isVisible()) {
        trayIcon->show();

        qDebug() << "Tray icon shown, is visible:" << trayIcon->isVisible();

        if (trayIcon->isVisible()) {
            trayIcon->showMessage(
                "App Usage Monitor",
                "Application is running in system tray\nDouble-click icon to show window",
                QSystemTrayIcon::Information,
                3000
                );
        }
    }
}

void MainWindow::updateDateComboBox()
{
    if (updatingUI) return;
    updatingUI = true;

    dateComboBox->clear();

    QVector<QDate> dates = appMonitor->getAvailableDates();

    if (dates.isEmpty()) {
        dateComboBox->addItem("No data available", QDate());
    } else {
        for (const QDate &date : dates) {
            QString displayText = date.toString("dd.MM.yyyy") +
                                  QString(" (%1 apps)").arg(appMonitor->getDailyStats(date).size());
            dateComboBox->addItem(displayText, date);
        }

        QDate currentDate = dateEdit->date();
        for (int i = 0; i < dateComboBox->count(); ++i) {
            if (dateComboBox->itemData(i).toDate() == currentDate) {
                dateComboBox->setCurrentIndex(i);
                break;
            }
        }
    }

    updatingUI = false;
}

void MainWindow::onComboBoxDateChanged()
{
    if (updatingUI || dateComboBox->currentIndex() < 0) return;

    updatingUI = true;

    QDate selectedDate = dateComboBox->currentData().toDate();
    if (selectedDate.isValid()) {
        dateEdit->blockSignals(true);
        dateEdit->setDate(selectedDate);
        dateEdit->blockSignals(false);

        displayStatsForDate(selectedDate);
        selectedDateLabel->setText("Selected: " + selectedDate.toString("dd.MM.yyyy"));
    }

    updatingUI = false;
}

void MainWindow::onDateEditChanged(const QDate &date)
{
    if (updatingUI || !date.isValid()) return;

    updatingUI = true;

    for (int i = 0; i < dateComboBox->count(); ++i) {
        if (dateComboBox->itemData(i).toDate() == date) {
            dateComboBox->setCurrentIndex(i);
            break;
        }
    }

    displayStatsForDate(date);
    selectedDateLabel->setText("Selected: " + date.toString("dd.MM.yyyy"));

    updatingUI = false;
}

void MainWindow::displayStatsForDate(const QDate &date)
{
    if (!date.isValid()) {
        return;
    }

    QVector<DailyAppData> stats = appMonitor->getDailyStats(date);
    qint64 totalTime = appMonitor->getTotalTimeForDate(date);

    totalTimeLabel->setText(QString("Total usage time: %1").arg(formatTime(totalTime)));

    tableWidget->setRowCount(stats.size());

    for (int i = 0; i < stats.size(); ++i) {
        const DailyAppData &app = stats[i];

        QTableWidgetItem *nameItem = new QTableWidgetItem(app.name);
        tableWidget->setItem(i, 0, nameItem);

        QTableWidgetItem *timeItem = new QTableWidgetItem(formatTime(app.totalTime));
        timeItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        tableWidget->setItem(i, 1, timeItem);

        QString lastActiveStr = app.lastActive.isValid() ?
                                    app.lastActive.toString("HH:mm:ss") : "N/A";
        QTableWidgetItem *lastActiveItem = new QTableWidgetItem(lastActiveStr);
        lastActiveItem->setTextAlignment(Qt::AlignCenter);
        tableWidget->setItem(i, 2, lastActiveItem);
    }

}

QString MainWindow::formatTime(qint64 seconds) const
{
    if (seconds < 60) {
        return QString("%1 sec").arg(seconds);
    } else if (seconds < 3600) {
        qint64 minutes = seconds / 60;
        qint64 remainingSeconds = seconds % 60;
        return QString("%1 min %2 sec").arg(minutes).arg(remainingSeconds);
    } else {
        qint64 hours = seconds / 3600;
        qint64 minutes = (seconds % 3600) / 60;
        qint64 remainingSeconds = seconds % 60;
        return QString("%1 h %2 min %3 sec").arg(hours).arg(minutes).arg(remainingSeconds);
    }
}

void MainWindow::updateStatistics()
{
    updateDateComboBox();
}

void MainWindow::onTrayIconActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::DoubleClick) {
        showWindow();
    }
}

void MainWindow::showWindow()
{
    show();
    activateWindow();
    raise();
    updateDateComboBox();
}

void MainWindow::hideWindow()
{
    hide();
}

void MainWindow::exitApplication()
{
    if (appMonitor) {
        appMonitor->stopMonitoring();
    }
    qApp->quit();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    hide();
    event->ignore();
}
