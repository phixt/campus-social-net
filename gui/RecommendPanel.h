#pragma once

#include "SocialGuards.h"

#include <QString>
#include <QVector>
#include <QWidget>

#include <atomic>

class GraphCanvas;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class QThread;

struct GuiBenchDatasetResult {
    QString label;
    bool loaded = false;
    size_t students = 0;
    size_t edges = 0;

    double hashMs = 0.0;
    double linearMs = 0.0;
    bool lookupOk = false;

    double heapMs = 0.0;
    double fullsortMs = 0.0;
    bool recMatch = false;

    double dsuMs = 0.0;
    double bfsMs = 0.0;
    bool compMatch = false;
};

/*
 * Tab 3：推荐、排行榜与 500 vs 5000 双规模性能对比面板（成员 C 模块联调验收）
 * - Top-K 好友推荐（小根堆主接口 + 全排序基线对拍 + 一键加好友）
 * - 度数 / 20轮 PageRank 影响力排行榜
 * - 后台线程 500 vs 5000 性能基准评测与加速比柱状图
 */
class RecommendPanel : public QWidget {
    Q_OBJECT

public:
    explicit RecommendPanel(QWidget *parent = nullptr);
    ~RecommendPanel() override;

    void setEngine(SocialEngine *engine);
    void setGraphCanvas(GraphCanvas *canvas);
    void setDataDirectory(const QString &dir);
    void setSelectedStudentId(const QString &studentId);
    void onDatasetReset();
    void refreshLeaderboard();
    void recommendForStudent(const QString &studentId);

signals:
    void studentFocusRequested(const QString &studentId);
    void dataMutated(const QString &reason);
    void statusMessage(const QString &message);

private slots:
    void onRunRecommendClicked();
    void onRefreshLeaderboardClicked();
    void onRunBenchmarkClicked();
    void onCopyMarkdownClicked();
    void onBenchmarkFinished(
        const GuiBenchDatasetResult &res500,
        const GuiBenchDatasetResult &res5000,
        const QString &errorMessage
    );

private:
    class SpeedupChartWidget;

    void setupUi();
    QWidget *createRecommendTab();
    QWidget *createLeaderboardTab();
    QWidget *createBenchmarkTab();
    void addRecommendedFriend(const QString &targetId, const QString &candidateId);
    QString buildMarkdownReport() const;

    SocialEngine *engine_ = nullptr;
    GraphCanvas *canvas_ = nullptr;
    QString dataDir_;
    QString currentSelectedId_;
    QString lastRecommendTargetId_;

    QTabWidget *subTabs_ = nullptr;

    // 推荐子页
    QLineEdit *recTargetEdit_ = nullptr;
    QSpinBox *recTopKSpin_ = nullptr;
    QCheckBox *recVerifyCheck_ = nullptr;
    QLabel *recSummaryLabel_ = nullptr;
    QLabel *recVerifyLabel_ = nullptr;
    QTableWidget *recTable_ = nullptr;

    // 排行榜子页
    QComboBox *rankByCombo_ = nullptr;
    QSpinBox *rankTopKSpin_ = nullptr;
    QLabel *rankSummaryLabel_ = nullptr;
    QTableWidget *rankTable_ = nullptr;

    // 性能评测子页
    QPushButton *btnRunBench_ = nullptr;
    QPushButton *btnCopyMd_ = nullptr;
    QLabel *benchStatusLabel_ = nullptr;
    QTableWidget *benchTable_ = nullptr;
    SpeedupChartWidget *speedupChart_ = nullptr;
    GuiBenchDatasetResult lastBench500_;
    GuiBenchDatasetResult lastBench5000_;
    bool hasBenchResult_ = false;
    QThread *benchThread_ = nullptr;
    std::atomic<bool> benchCancelled_{false};
};

Q_DECLARE_METATYPE(GuiBenchDatasetResult)
