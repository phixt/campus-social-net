#pragma once

#include "SocialGuards.h"

#include <QString>
#include <QVector>
#include <QWidget>

class GraphCanvas;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class QTextEdit;
class QTimer;

/*
 * Tab 2：图分析、Trace 逐帧动画与选做模块（成员 B 模块联调验收）
 * - 1/2 度好友查询与高亮
 * - BFS 最短关系链 + SocialTrace QTimer 逐帧动画
 * - 连通分量与孤立点统计（DSU 主实现 + BFS 对拍验证）
 * - 选做：消息传播模拟动画 + LPA 社群划分着色
 */
class AnalysisPanel : public QWidget {
    Q_OBJECT

public:
    explicit AnalysisPanel(QWidget *parent = nullptr);
    ~AnalysisPanel() override = default;

    void setEngine(SocialEngine *engine);
    void setGraphCanvas(GraphCanvas *canvas);
    void setSelectedStudentId(const QString &studentId);
    void onDatasetReset();

    void queryNeighborhoodFor(const QString &studentId);
    void setPathSource(const QString &studentId);
    void setPathTarget(const QString &studentId);

signals:
    void studentFocusRequested(const QString &studentId);
    void statusMessage(const QString &message);

private slots:
    // 1/2 度好友
    void onQueryNeighborhoodClicked();

    // 最短链与 Trace 动画
    void onRunShortestPathClicked();
    void onPathPlayToggle();
    void onPathStepOnce();
    void onPathResetReplay();
    void onPathTimerTick();

    // 连通分量与孤立点
    void onAnalyzeComponentsClicked();

    // 消息传播与社群划分
    void onRunBroadcastClicked();
    void onWavePlayToggle();
    void onWaveStepOnce();
    void onWaveResetReplay();
    void onWaveTimerTick();
    void onDetectCommunitiesClicked();
    void onClearCommunityColorClicked();

private:
    void setupUi();
    QWidget *createNeighborhoodTab();
    QWidget *createShortestPathTab();
    QWidget *createComponentsTab();
    QWidget *createExtensionsTab();

    void stopAllAnimations();
    void populateStudentTable(QTableWidget *table, const SocialStudent *items, size_t count);
    void applyPathTraceStep(size_t index);
    void applyWaveTraceStep(size_t index);
    int intervalForSpeedCombo(const QComboBox *combo) const;

    SocialEngine *engine_ = nullptr;
    GraphCanvas *canvas_ = nullptr;
    QString currentSelectedId_;
    QTabWidget *subTabs_ = nullptr;

    // 1/2 度好友控件
    QLineEdit *nbIdEdit_ = nullptr;
    QLabel *nbSummaryLabel_ = nullptr;
    QTableWidget *firstDegreeTable_ = nullptr;
    QTableWidget *secondDegreeTable_ = nullptr;

    // 最短链与动画控件
    QLineEdit *pathSrcEdit_ = nullptr;
    QLineEdit *pathDstEdit_ = nullptr;
    QLabel *pathSummaryLabel_ = nullptr;
    QTextEdit *pathText_ = nullptr;
    QProgressBar *pathProgress_ = nullptr;
    QLabel *pathStepLabel_ = nullptr;
    QPushButton *btnPathPlay_ = nullptr;
    QPushButton *btnPathStep_ = nullptr;
    QPushButton *btnPathReset_ = nullptr;
    QComboBox *pathSpeedCombo_ = nullptr;
    QTimer *pathTimer_ = nullptr;
    social_gui::TraceGuard pathTrace_;
    QVector<QString> currentPathIds_;
    size_t pathCursor_ = 0;

    // 连通分量控件
    QCheckBox *verifyBfsCheck_ = nullptr;
    QLabel *compSummaryLabel_ = nullptr;
    QLabel *compVerifyLabel_ = nullptr;
    QTextEdit *compSizesText_ = nullptr;
    QTableWidget *isolatedTable_ = nullptr;

    // 消息传播控件
    QLineEdit *waveSrcEdit_ = nullptr;
    QSpinBox *waveStepsSpin_ = nullptr;
    QDoubleSpinBox *waveProbSpin_ = nullptr;
    QSpinBox *waveSeedSpin_ = nullptr;
    QLabel *waveSummaryLabel_ = nullptr;
    QProgressBar *waveProgress_ = nullptr;
    QPushButton *btnWavePlay_ = nullptr;
    QPushButton *btnWaveStep_ = nullptr;
    QPushButton *btnWaveReset_ = nullptr;
    QComboBox *waveSpeedCombo_ = nullptr;
    QTimer *waveTimer_ = nullptr;
    social_gui::TraceGuard waveTrace_;
    QString waveSrcId_;
    size_t waveCursor_ = 0;

    // LPA 社群划分控件
    QSpinBox *lpaIterSpin_ = nullptr;
    QLabel *lpaSummaryLabel_ = nullptr;
    QTableWidget *lpaTable_ = nullptr;
};
