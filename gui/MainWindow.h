#pragma once

#include "SocialGuards.h"

#include <QMainWindow>
#include <QString>

class AnalysisPanel;
class DataPanel;
class GraphCanvas;
class RecommendPanel;
class QLabel;
class QPushButton;
class QTabWidget;
class QWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

    SocialEngine *engine() const { return engine_.get(); }
    GraphCanvas *graphCanvas() const { return graphCanvas_; }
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
    void onStudentSelected(const QString &studentId);
    void onHighlightStudentNeighborhood(const QString &studentId);
    void refreshAllViews(const QString &reason = QString());

private:
    void setupMenuBar();
    void setupToolBar();
    void setupCentralLayout();
    void setupStatusBar();
    void updateStatsSummary();
    void updateSelectionCard();

    social_gui::EngineGuard engine_;
    QString currentDatasetLabel_;
    QString selectedStudentId_;

    GraphCanvas *graphCanvas_ = nullptr;
    DataPanel *dataPanel_ = nullptr;
    AnalysisPanel *analysisPanel_ = nullptr;
    RecommendPanel *recommendPanel_ = nullptr;
    QTabWidget *rightTabs_ = nullptr;
    QLabel *selectionCardLabel_ = nullptr;
    QPushButton *btnSelFocus_ = nullptr;
    QPushButton *btnSelNeighbors_ = nullptr;
    QPushButton *btnSelRecommend_ = nullptr;
    QLabel *datasetBadgeLabel_ = nullptr;
    QLabel *statsStatusLabel_ = nullptr;
    QLabel *modeStatusLabel_ = nullptr;
};
