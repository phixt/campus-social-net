#pragma once

#include "SocialGuards.h"

#include <QMainWindow>
#include <QString>

class QLabel;
class QTabWidget;
class QWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

    SocialEngine *engine() const { return engine_.get(); }
    QString dataDirectory() const;

    bool loadPresetDataset(const QString &tag);
    bool importCsvFiles(const QString &studentsPath, const QString &edgesPath, const QString &label);
    bool exportCsvFiles(const QString &studentsPath, const QString &edgesPath);

public slots:
    void onQuickLoadTiny();
    void onQuickLoad500();
    void onQuickLoad5000();
    void onImportCsvDialog();
    void onExportCsvDialog();
    void onClearEngine();
    void onShowAboutDialog();
    void refreshAllViews(const QString &reason = QString());

private:
    void setupMenuBar();
    void setupToolBar();
    void setupCentralLayout();
    void setupStatusBar();
    void updateStatsSummary();
    QWidget *createPlaceholderTab(const QString &title, const QString &desc);

    social_gui::EngineGuard engine_;
    QString currentDatasetLabel_;
    QString selectedStudentId_;

    QTabWidget *rightTabs_ = nullptr;
    QLabel *canvasPlaceholderLabel_ = nullptr;
    QLabel *selectionCardLabel_ = nullptr;
    QLabel *datasetBadgeLabel_ = nullptr;
    QLabel *statsStatusLabel_ = nullptr;
    QLabel *modeStatusLabel_ = nullptr;
};
