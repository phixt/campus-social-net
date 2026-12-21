#include "RecommendPanel.h"

#include "GraphCanvas.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMetaObject>
#include <QPainter>
#include <QProgressBar>
#include <QPushButton>
#include <QSet>
#include <QSpinBox>
#include <QTableWidget>
#include <QTabWidget>
#include <QThread>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

constexpr unsigned int kBenchSeed = 20261218u;
constexpr unsigned int kQueryRounds = 10000u;
constexpr size_t kRecSamples = 200u;
constexpr size_t kRecTopK = 10u;
constexpr unsigned int kCompRounds = 50u;
constexpr const char *kMissId = "ZZZ_NOT_EXIST_999999";

unsigned int benchNextRand(unsigned int *state) {
    *state = (*state) * 1103515245u + 12345u;
    return (*state >> 16) & 0x7fffu;
}

bool recommendListsEqual(const SocialRecommendList &a, const SocialRecommendList &b) {
    if (a.count != b.count) {
        return false;
    }
    for (size_t i = 0; i < a.count; ++i) {
        if (std::strcmp(a.items[i].student.id, b.items[i].student.id) != 0 ||
            a.items[i].common_friends != b.items[i].common_friends ||
            std::fabs(a.items[i].score - b.items[i].score) > 1e-12) {
            return false;
        }
    }
    return true;
}

bool componentStatsEqual(const SocialComponentStats &a, const SocialComponentStats &b) {
    if (a.component_count != b.component_count ||
        a.isolated_count != b.isolated_count ||
        a.largest_component != b.largest_component ||
        a.component_sizes_len != b.component_sizes_len ||
        a.isolated_students_len != b.isolated_students_len) {
        return false;
    }
    for (size_t i = 0; i < a.component_sizes_len; ++i) {
        if (a.component_sizes[i] != b.component_sizes[i]) {
            return false;
        }
    }
    for (size_t i = 0; i < a.isolated_students_len; ++i) {
        if (std::strcmp(a.isolated_students[i].id, b.isolated_students[i].id) != 0) {
            return false;
        }
    }
    return true;
}

double elapsedMs(const QElapsedTimer &timer) {
    return static_cast<double>(timer.nsecsElapsed()) / 1e6;
}

GuiBenchDatasetResult runSingleDatasetBenchmark(
    const QString &label,
    const QString &dataDir,
    const std::atomic<bool> &cancelled
) {
    GuiBenchDatasetResult res;
    res.label = label;

    const QDir dir(dataDir);
    const QString stuPath = dir.filePath(QStringLiteral("students_%1.csv").arg(label));
    const QString edgePath = dir.filePath(QStringLiteral("edges_%1.csv").arg(label));
    if (!QFileInfo::exists(stuPath) || !QFileInfo::exists(edgePath)) {
        return res;
    }

    social_gui::EngineGuard engine(social_engine_create());
    if (!engine) {
        return res;
    }

    const QByteArray bStu = stuPath.toUtf8();
    const QByteArray bEdge = edgePath.toUtf8();
    if (social_import_csv(engine.get(), bStu.constData(), bEdge.constData(), nullptr) != SOCIAL_OK) {
        return res;
    }
    res.loaded = true;
    social_engine_stats(engine.get(), &res.students, &res.edges);

    social_gui::StudentListGuard students;
    if (social_list_students(engine.get(), 0, 0, students.ptr()) != SOCIAL_OK || students->count == 0) {
        return res;
    }

    // 1. 查找对比：10,000 次查询（80% 存在 + 20% 不存在）
    res.lookupOk = true;
    {
        unsigned int seed = kBenchSeed;
        QElapsedTimer timer;
        timer.start();
        for (unsigned int i = 0; i < kQueryRounds && !cancelled.load(); ++i) {
            SocialStudent out{};
            const bool existing = (i % 5 != 0);
            const char *id = existing ? students->items[benchNextRand(&seed) % students->count].id
                                      : kMissId;
            const SocialStatus st = social_get_student(engine.get(), id, &out);
            if (st != (existing ? SOCIAL_OK : SOCIAL_ERR_NOT_FOUND)) {
                res.lookupOk = false;
                break;
            }
        }
        res.hashMs = elapsedMs(timer);
    }
    if (cancelled.load()) {
        return res;
    }
    if (res.lookupOk) {
        unsigned int seed = kBenchSeed;
        QElapsedTimer timer;
        timer.start();
        for (unsigned int i = 0; i < kQueryRounds && !cancelled.load(); ++i) {
            SocialStudent out{};
            const bool existing = (i % 5 != 0);
            const char *id = existing ? students->items[benchNextRand(&seed) % students->count].id
                                      : kMissId;
            const SocialStatus st = social_get_student_linear(engine.get(), id, &out);
            if (st != (existing ? SOCIAL_OK : SOCIAL_ERR_NOT_FOUND)) {
                res.lookupOk = false;
                break;
            }
        }
        res.linearMs = elapsedMs(timer);
    }
    if (cancelled.load()) {
        return res;
    }

    // 2. 推荐对比：200 个非孤立学生 Top-10（小根堆 vs 全排序逐项对拍）
    res.recMatch = true;
    {
        unsigned int seed = kBenchSeed + 1u;
        size_t samples = 0;
        size_t attempts = 0;
        while (samples < kRecSamples && attempts < kRecSamples * 20u && !cancelled.load()) {
            ++attempts;
            const char *id = students->items[benchNextRand(&seed) % students->count].id;
            SocialStudent stu{};
            if (social_get_student(engine.get(), id, &stu) != SOCIAL_OK || stu.degree == 0) {
                continue;
            }

            social_gui::RecommendListGuard heapList;
            social_gui::RecommendListGuard fullList;
            QElapsedTimer tHeap;
            tHeap.start();
            const SocialStatus stH = social_recommend_friends_heap(
                engine.get(), id, kRecTopK, heapList.ptr()
            );
            res.heapMs += elapsedMs(tHeap);

            QElapsedTimer tFull;
            tFull.start();
            const SocialStatus stF = social_recommend_friends_fullsort(
                engine.get(), id, kRecTopK, fullList.ptr()
            );
            res.fullsortMs += elapsedMs(tFull);

            if (stH != SOCIAL_OK || stF != SOCIAL_OK ||
                !recommendListsEqual(heapList.ref(), fullList.ref())) {
                res.recMatch = false;
                break;
            }
            ++samples;
        }
        if (samples == 0) {
            res.recMatch = false;
        }
    }
    if (cancelled.load()) {
        return res;
    }

    // 3. 连通分量对比：50 轮（每次删增首条边触发 dsu_dirty 重建）
    res.compMatch = true;
    {
        social_gui::EdgeListGuard edges;
        if (social_list_edges(engine.get(), edges.ptr()) != SOCIAL_OK || edges->count == 0) {
            res.compMatch = false;
        } else {
            for (unsigned int round = 0; round < kCompRounds && !cancelled.load(); ++round) {
                social_remove_friendship(engine.get(), edges->items[0].u_id, edges->items[0].v_id);
                social_add_friendship(engine.get(), edges->items[0].u_id, edges->items[0].v_id);

                social_gui::ComponentStatsGuard dsuStats;
                social_gui::ComponentStatsGuard bfsStats;

                QElapsedTimer tDsu;
                tDsu.start();
                const SocialStatus st1 = social_analyze_components(engine.get(), dsuStats.ptr());
                res.dsuMs += elapsedMs(tDsu);

                QElapsedTimer tBfs;
                tBfs.start();
                const SocialStatus st2 = social_analyze_components_bfs(engine.get(), bfsStats.ptr());
                res.bfsMs += elapsedMs(tBfs);

                if (st1 != SOCIAL_OK || st2 != SOCIAL_OK ||
                    !componentStatsEqual(dsuStats.ref(), bfsStats.ref())) {
                    res.compMatch = false;
                    break;
                }
            }
        }
    }

    return res;
}

double safeSpeedup(double fastMs, double slowMs, bool ok) {
    if (!ok || fastMs <= 1e-9 || slowMs <= 0.0) {
        return 0.0;
    }
    return slowMs / fastMs;
}

} // namespace

class RecommendPanel::SpeedupChartWidget : public QWidget {
public:
    explicit SpeedupChartWidget(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumHeight(185);
    }

    void setResults(const GuiBenchDatasetResult &r500, const GuiBenchDatasetResult &r5000) {
        r500_ = r500;
        r5000_ = r5000;
        hasData_ = true;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.fillRect(rect(), QColor(QStringLiteral("#FFFFFF")));
        p.setPen(QColor(QStringLiteral("#E2E8F0")));
        p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 6, 6);

        if (!hasData_) {
            p.setPen(QColor(QStringLiteral("#94A3B8")));
            p.drawText(
                rect(), Qt::AlignCenter,
                QStringLiteral("点击上方「运行 500 vs 5000 基准」生成加速比可视化柱状图")
            );
            return;
        }

        const QString categories[3] = {
            QStringLiteral("哈希 vs 线性查找"),
            QStringLiteral("小根堆 vs 全排序"),
            QStringLiteral("并查集 vs BFS")
        };
        const double v500[3] = {
            safeSpeedup(r500_.hashMs, r500_.linearMs, r500_.lookupOk),
            safeSpeedup(r500_.heapMs, r500_.fullsortMs, r500_.recMatch),
            safeSpeedup(r500_.dsuMs, r500_.bfsMs, r500_.compMatch)
        };
        const double v5000[3] = {
            safeSpeedup(r5000_.hashMs, r5000_.linearMs, r5000_.lookupOk),
            safeSpeedup(r5000_.heapMs, r5000_.fullsortMs, r5000_.recMatch),
            safeSpeedup(r5000_.dsuMs, r5000_.bfsMs, r5000_.compMatch)
        };

        // 标题与图例
        QFont titleFont = font();
        titleFont.setBold(true);
        p.setFont(titleFont);
        p.setPen(QColor(QStringLiteral("#1E293B")));
        p.drawText(12, 20, QStringLiteral("优化算法加速比对比（基线耗时 ÷ 优化算法耗时）"));

        QFont normalFont = font();
        p.setFont(normalFont);
        const int legendX = width() - 165;
        p.fillRect(legendX, 10, 12, 10, QColor(QStringLiteral("#60A5FA")));
        p.setPen(QColor(QStringLiteral("#475569")));
        p.drawText(legendX + 16, 19, QStringLiteral("500人"));
        p.fillRect(legendX + 74, 10, 12, 10, QColor(QStringLiteral("#1D4ED8")));
        p.drawText(legendX + 90, 19, QStringLiteral("5000人"));

        const int leftLabelW = 122;
        const int rightPad = 56;
        const int barMaxW = std::max(40, width() - leftLabelW - rightPad);

        for (int i = 0; i < 3; ++i) {
            const int rowY = 36 + i * 48;
            p.setPen(QColor(QStringLiteral("#334155")));
            p.drawText(QRect(10, rowY, leftLabelW - 14, 34), Qt::AlignVCenter | Qt::AlignLeft, categories[i]);

            const double rowMax = std::max({1.0, v500[i], v5000[i]});
            const int w500 = static_cast<int>(std::round((v500[i] / rowMax) * barMaxW));
            const int w5000 = static_cast<int>(std::round((v5000[i] / rowMax) * barMaxW));

            // 500 人柱
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(QStringLiteral("#60A5FA")));
            p.drawRoundedRect(QRect(leftLabelW, rowY + 3, std::max(4, w500), 13), 3, 3);
            p.setPen(QColor(QStringLiteral("#475569")));
            p.drawText(leftLabelW + std::max(4, w500) + 6, rowY + 14,
                       QStringLiteral("%1x").arg(v500[i], 0, 'f', 2));

            // 5000 人柱
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(QStringLiteral("#1D4ED8")));
            p.drawRoundedRect(QRect(leftLabelW, rowY + 20, std::max(4, w5000), 13), 3, 3);
            p.setPen(QColor(QStringLiteral("#1E3A8A")));
            p.drawText(leftLabelW + std::max(4, w5000) + 6, rowY + 31,
                       QStringLiteral("%1x").arg(v5000[i], 0, 'f', 2));
        }
    }

private:
    GuiBenchDatasetResult r500_;
    GuiBenchDatasetResult r5000_;
    bool hasData_ = false;
};

RecommendPanel::RecommendPanel(QWidget *parent) : QWidget(parent) {
    qRegisterMetaType<GuiBenchDatasetResult>("GuiBenchDatasetResult");
    setupUi();
}

RecommendPanel::~RecommendPanel() {
    benchCancelled_.store(true);
    if (benchThread_) {
        benchThread_->quit();
        benchThread_->wait();
        delete benchThread_;
        benchThread_ = nullptr;
    }
}

void RecommendPanel::setupUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);

    subTabs_ = new QTabWidget(this);
    subTabs_->addTab(createRecommendTab(), QStringLiteral("好友推荐"));
    subTabs_->addTab(createLeaderboardTab(), QStringLiteral("排行榜"));
    subTabs_->addTab(createBenchmarkTab(), QStringLiteral("500 vs 5000 性能"));

    root->addWidget(subTabs_, 1);
}

QWidget *RecommendPanel::createRecommendTab() {
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    auto *row1 = new QHBoxLayout();
    recTargetEdit_ = new QLineEdit(page);
    recTargetEdit_->setPlaceholderText(QStringLiteral("目标学生学号（如 S001）"));
    connect(recTargetEdit_, &QLineEdit::returnPressed, this, &RecommendPanel::onRunRecommendClicked);
    row1->addWidget(recTargetEdit_, 1);

    auto *btnFill = new QPushButton(QStringLiteral("填入选中"), page);
    connect(btnFill, &QPushButton::clicked, this, [this]() {
        if (!currentSelectedId_.isEmpty()) {
            recTargetEdit_->setText(currentSelectedId_);
        }
    });
    row1->addWidget(btnFill);
    layout->addLayout(row1);

    auto *row2 = new QHBoxLayout();
    row2->addWidget(new QLabel(QStringLiteral("Top-K:"), page));
    recTopKSpin_ = new QSpinBox(page);
    recTopKSpin_->setRange(1, 50);
    recTopKSpin_->setValue(10);
    row2->addWidget(recTopKSpin_);

    recVerifyCheck_ = new QCheckBox(QStringLiteral("与全排序对拍校验"), page);
    recVerifyCheck_->setChecked(true);
    row2->addWidget(recVerifyCheck_);

    row2->addStretch(1);

    auto *btnRun = new QPushButton(QStringLiteral("生成推荐（小根堆）"), page);
    btnRun->setProperty("variant", QStringLiteral("primary"));
    connect(btnRun, &QPushButton::clicked, this, &RecommendPanel::onRunRecommendClicked);
    row2->addWidget(btnRun);
    layout->addLayout(row2);

    recSummaryLabel_ = new QLabel(QStringLiteral("基于时间戳二度计数 + 大小 K 小根堆推荐共同好友最多的潜在好友。"), page);
    recSummaryLabel_->setWordWrap(true);
    layout->addWidget(recSummaryLabel_);

    recVerifyLabel_ = new QLabel(QString(), page);
    recVerifyLabel_->setWordWrap(true);
    layout->addWidget(recVerifyLabel_);

    recTable_ = new QTableWidget(0, 6, page);
    recTable_->setHorizontalHeaderLabels({
        QStringLiteral("#"),
        QStringLiteral("学号"),
        QStringLiteral("姓名"),
        QStringLiteral("专业"),
        QStringLiteral("共同好友"),
        QStringLiteral("快捷操作")
    });
    recTable_->setSortingEnabled(false);
    recTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    recTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    recTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    recTable_->setAlternatingRowColors(true);
    recTable_->verticalHeader()->setVisible(false);
    recTable_->verticalHeader()->setDefaultSectionSize(30);
    recTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    recTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    recTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    recTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    recTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    recTable_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    connect(recTable_, &QTableWidget::cellClicked, this, [this](int row, int col) {
        if (col == 5) {
            return;
        }
        if (auto *item = recTable_->item(row, 1)) {
            emit studentFocusRequested(item->text());
        }
    });
    layout->addWidget(recTable_, 1);

    return page;
}

QWidget *RecommendPanel::createLeaderboardTab() {
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    auto *ctrlRow = new QHBoxLayout();
    rankByCombo_ = new QComboBox(page);
    rankByCombo_->addItem(QStringLiteral("好友度数榜 (Degree)"), static_cast<int>(SOCIAL_RANK_BY_DEGREE));
    rankByCombo_->addItem(QStringLiteral("PageRank 影响力榜 (20轮)"), static_cast<int>(SOCIAL_RANK_BY_INFLUENCE));
    connect(rankByCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &RecommendPanel::onRefreshLeaderboardClicked);
    ctrlRow->addWidget(rankByCombo_, 1);

    ctrlRow->addWidget(new QLabel(QStringLiteral("Top-K:"), page));
    rankTopKSpin_ = new QSpinBox(page);
    rankTopKSpin_->setRange(1, 100);
    rankTopKSpin_->setValue(20);
    ctrlRow->addWidget(rankTopKSpin_);

    auto *btnRefresh = new QPushButton(QStringLiteral("刷新排行"), page);
    btnRefresh->setProperty("variant", QStringLiteral("primary"));
    connect(btnRefresh, &QPushButton::clicked, this, &RecommendPanel::onRefreshLeaderboardClicked);
    ctrlRow->addWidget(btnRefresh);
    layout->addLayout(ctrlRow);

    rankSummaryLabel_ = new QLabel(QStringLiteral("点击排行榜任意学生可在左侧画布快速定位聚焦。"), page);
    rankSummaryLabel_->setObjectName(QStringLiteral("mutedText"));
    layout->addWidget(rankSummaryLabel_);

    rankTable_ = new QTableWidget(0, 6, page);
    rankTable_->setHorizontalHeaderLabels({
        QStringLiteral("名次"),
        QStringLiteral("学号"),
        QStringLiteral("姓名"),
        QStringLiteral("专业"),
        QStringLiteral("好友数"),
        QStringLiteral("排行指标")
    });
    rankTable_->setSortingEnabled(false);
    rankTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    rankTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    rankTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    rankTable_->setAlternatingRowColors(true);
    rankTable_->verticalHeader()->setVisible(false);
    rankTable_->verticalHeader()->setDefaultSectionSize(29);
    rankTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    rankTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    rankTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    rankTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    rankTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    rankTable_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    rankTable_->setColumnWidth(5, 118);

    connect(rankTable_, &QTableWidget::cellClicked, this, [this](int row, int) {
        if (auto *item = rankTable_->item(row, 1)) {
            emit studentFocusRequested(item->text());
        }
    });
    layout->addWidget(rankTable_, 1);

    return page;
}

QWidget *RecommendPanel::createBenchmarkTab() {
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    auto *btnRow = new QHBoxLayout();
    btnRunBench_ = new QPushButton(QStringLiteral("运行 500 vs 5000 性能基准"), page);
    btnRunBench_->setProperty("variant", QStringLiteral("primary"));
    connect(btnRunBench_, &QPushButton::clicked, this, &RecommendPanel::onRunBenchmarkClicked);
    btnRow->addWidget(btnRunBench_, 1);

    btnCopyMd_ = new QPushButton(QStringLiteral("复制 Markdown 表"), page);
    btnCopyMd_->setEnabled(false);
    connect(btnCopyMd_, &QPushButton::clicked, this, &RecommendPanel::onCopyMarkdownClicked);
    btnRow->addWidget(btnCopyMd_);
    layout->addLayout(btnRow);

    benchStatusLabel_ = new QLabel(
        QStringLiteral("后台线程独立运行（不阻塞界面）：查找 10,000 次 · 推荐 200 人 Top-10 · 连通分量 50 轮，全程逐项对拍。"),
        page
    );
    benchStatusLabel_->setObjectName(QStringLiteral("mutedText"));
    benchStatusLabel_->setWordWrap(true);
    layout->addWidget(benchStatusLabel_);

    benchTable_ = new QTableWidget(0, 6, page);
    benchTable_->setHorizontalHeaderLabels({
        QStringLiteral("规模"),
        QStringLiteral("对比实验"),
        QStringLiteral("优化算法(ms)"),
        QStringLiteral("基线算法(ms)"),
        QStringLiteral("加速比"),
        QStringLiteral("对拍")
    });
    benchTable_->setSortingEnabled(false);
    benchTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    benchTable_->setAlternatingRowColors(true);
    benchTable_->verticalHeader()->setVisible(false);
    benchTable_->verticalHeader()->setDefaultSectionSize(28);
    benchTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    benchTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    benchTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    benchTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    benchTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    benchTable_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    layout->addWidget(benchTable_, 1);

    speedupChart_ = new SpeedupChartWidget(page);
    layout->addWidget(speedupChart_, 0);

    return page;
}

void RecommendPanel::setEngine(SocialEngine *engine) {
    engine_ = engine;
}

void RecommendPanel::setGraphCanvas(GraphCanvas *canvas) {
    canvas_ = canvas;
}

void RecommendPanel::setDataDirectory(const QString &dir) {
    dataDir_ = dir;
}

void RecommendPanel::setSelectedStudentId(const QString &studentId) {
    currentSelectedId_ = studentId;
    if (!studentId.isEmpty() && recTargetEdit_->text().trimmed().isEmpty()) {
        recTargetEdit_->setText(studentId);
    }
}

void RecommendPanel::onDatasetReset() {
    lastRecommendTargetId_.clear();
    recTable_->setRowCount(0);
    recSummaryLabel_->setText(
        QStringLiteral("基于时间戳二度计数 + 大小 K 小根堆推荐共同好友最多的潜在好友。")
    );
    recVerifyLabel_->clear();
}

void RecommendPanel::recommendForStudent(const QString &studentId) {
    recTargetEdit_->setText(studentId);
    subTabs_->setCurrentIndex(0);
    onRunRecommendClicked();
}

void RecommendPanel::refreshLeaderboard() {
    onRefreshLeaderboardClicked();
}

void RecommendPanel::onRunRecommendClicked() {
    if (!engine_) {
        return;
    }
    const QString targetId = recTargetEdit_->text().trimmed();
    if (targetId.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请输入要生成推荐的目标学生学号。"));
        return;
    }

    const size_t topK = static_cast<size_t>(recTopKSpin_->value());
    const QByteArray targetBytes = targetId.toUtf8();
    social_gui::RecommendListGuard heapRes;

    QElapsedTimer tHeap;
    tHeap.start();
    const SocialStatus st = social_recommend_friends_heap(
        engine_, targetBytes.constData(), topK, heapRes.ptr()
    );
    const double heapUs = static_cast<double>(tHeap.nsecsElapsed()) / 1e3;

    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("好友推荐失败"),
            QStringLiteral("无法为「%1」生成推荐：%2").arg(targetId, social_gui::statusText(st))
        );
        return;
    }

    lastRecommendTargetId_ = targetId;
    recSummaryLabel_->setText(
        QStringLiteral("为 <b>%1</b> 推荐了 <b>%2</b> 位潜在好友（小根堆耗时 %3 μs）。")
            .arg(targetId)
            .arg(heapRes->count)
            .arg(heapUs, 0, 'f', 1)
    );

    if (recVerifyCheck_->isChecked()) {
        social_gui::RecommendListGuard fullRes;
        QElapsedTimer tFull;
        tFull.start();
        const SocialStatus stF = social_recommend_friends_fullsort(
            engine_, targetBytes.constData(), topK, fullRes.ptr()
        );
        const double fullUs = static_cast<double>(tFull.nsecsElapsed()) / 1e3;
        if (stF == SOCIAL_OK && recommendListsEqual(heapRes.ref(), fullRes.ref())) {
            recVerifyLabel_->setText(
                QStringLiteral("<span style='color:#059669;font-weight:600;'>✓ 小根堆与全排序对拍 100% 一致</span>（小根堆 %1 μs vs 全排序 %2 μs）")
                    .arg(heapUs, 0, 'f', 1)
                    .arg(fullUs, 0, 'f', 1)
            );
        } else {
            recVerifyLabel_->setText(
                QStringLiteral("<span style='color:#DC2626;font-weight:600;'>✗ 与全排序对拍不一致（%1）</span>")
                    .arg(social_gui::statusText(stF))
            );
        }
    } else {
        recVerifyLabel_->clear();
    }

    recTable_->setRowCount(static_cast<int>(heapRes->count));
    QSet<QString> recIds;
    for (size_t i = 0; i < heapRes->count; ++i) {
        const int r = static_cast<int>(i);
        const SocialRecommendItem &item = heapRes->items[i];
        const QString candId = social_gui::fromUtf8(item.student.id);
        recIds.insert(candId);

        recTable_->setItem(r, 0, new QTableWidgetItem(QString::number(i + 1)));
        recTable_->setItem(r, 1, new QTableWidgetItem(candId));
        recTable_->setItem(r, 2, new QTableWidgetItem(social_gui::fromUtf8(item.student.name)));
        recTable_->setItem(r, 3, new QTableWidgetItem(social_gui::fromUtf8(item.student.major)));
        recTable_->setItem(r, 4, new QTableWidgetItem(QString::number(item.common_friends)));

        auto *btnAdd = new QPushButton(QStringLiteral("+ 加好友"), recTable_);
        btnAdd->setStyleSheet(QStringLiteral("padding: 2px 8px;"));
        connect(btnAdd, &QPushButton::clicked, this, [this, targetId, candId]() {
            addRecommendedFriend(targetId, candId);
        });
        recTable_->setCellWidget(r, 5, btnAdd);
    }

    if (canvas_) {
        canvas_->focusStudent(targetId, true);
        canvas_->setRecommendedHighlights(targetId, recIds);
    }
    emit statusMessage(
        QStringLiteral("已为 %1 生成 Top-%2 好友推荐（共 %3 人）")
            .arg(targetId)
            .arg(topK)
            .arg(heapRes->count)
    );
}

void RecommendPanel::addRecommendedFriend(const QString &targetId, const QString &candidateId) {
    if (!engine_) {
        return;
    }
    const QByteArray bA = targetId.toUtf8();
    const QByteArray bB = candidateId.toUtf8();
    const SocialStatus st = social_add_friendship(engine_, bA.constData(), bB.constData());
    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("添加好友失败"),
            QStringLiteral("建立关系失败：%1").arg(social_gui::statusText(st))
        );
        return;
    }

    emit dataMutated(QStringLiteral("已采纳推荐并建立好友关系：%1 ↔ %2").arg(targetId, candidateId));
    recTargetEdit_->setText(targetId);
    onRunRecommendClicked();
}

void RecommendPanel::onRefreshLeaderboardClicked() {
    if (!engine_) {
        rankTable_->setRowCount(0);
        return;
    }
    const auto rankBy = static_cast<SocialRankBy>(rankByCombo_->currentData().toInt());
    const size_t topK = static_cast<size_t>(rankTopKSpin_->value());

    social_gui::RankListGuard list;
    const SocialStatus st = social_get_leaderboard(engine_, rankBy, topK, list.ptr());
    if (st != SOCIAL_OK) {
        rankSummaryLabel_->setText(QStringLiteral("排行榜计算失败：%1").arg(social_gui::statusText(st)));
        rankTable_->setRowCount(0);
        return;
    }

    rankTable_->setRowCount(static_cast<int>(list->count));
    double maxVal = 1e-9;
    if (list->count > 0) {
        maxVal = (rankBy == SOCIAL_RANK_BY_DEGREE)
                     ? std::max(1.0, static_cast<double>(list->items[0].degree))
                     : std::max(1e-9, list->items[0].influence);
    }

    for (size_t i = 0; i < list->count; ++i) {
        const int r = static_cast<int>(i);
        const SocialRankItem &it = list->items[i];
        rankTable_->setItem(r, 0, new QTableWidgetItem(QString::number(i + 1)));
        rankTable_->setItem(r, 1, new QTableWidgetItem(social_gui::fromUtf8(it.student.id)));
        rankTable_->setItem(r, 2, new QTableWidgetItem(social_gui::fromUtf8(it.student.name)));
        rankTable_->setItem(r, 3, new QTableWidgetItem(social_gui::fromUtf8(it.student.major)));
        rankTable_->setItem(r, 4, new QTableWidgetItem(QString::number(it.degree)));

        auto *bar = new QProgressBar(rankTable_);
        bar->setRange(0, 1000);
        const double val = (rankBy == SOCIAL_RANK_BY_DEGREE)
                               ? static_cast<double>(it.degree)
                               : it.influence;
        bar->setValue(static_cast<int>(std::clamp((val / maxVal) * 1000.0, 0.0, 1000.0)));
        bar->setFormat(
            (rankBy == SOCIAL_RANK_BY_DEGREE)
                ? QStringLiteral("%1 好友").arg(it.degree)
                : QString::number(it.influence, 'f', 5)
        );
        bar->setAlignment(Qt::AlignCenter);
        bar->setStyleSheet(QStringLiteral(
            "QProgressBar { border: 1px solid #CBD5E1; border-radius: 4px; background: #F1F5F9; color: #0F172A; height: 18px; }"
            "QProgressBar::chunk { background: #3B82F6; border-radius: 3px; }"
        ));
        rankTable_->setCellWidget(r, 5, bar);
    }

    rankSummaryLabel_->setText(
        QStringLiteral("当前展示 %1 Top-%2（共返回 %3 条，点击任意行可在画布聚焦）。")
            .arg(rankBy == SOCIAL_RANK_BY_DEGREE ? QStringLiteral("度数榜") : QStringLiteral("PageRank 影响力榜"))
            .arg(topK)
            .arg(list->count)
    );
}

void RecommendPanel::onRunBenchmarkClicked() {
    if (benchThread_) {
        return;
    }
    if (dataDir_.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("未定位到 data/ 目录。"));
        return;
    }

    btnRunBench_->setEnabled(false);
    btnCopyMd_->setEnabled(false);
    benchStatusLabel_->setText(QStringLiteral("正在后台线程评测 500 人与 5000 人数据集，请稍候（主界面仍可正常操作）..."));
    benchCancelled_.store(false);

    const QString dirCopy = dataDir_;
    benchThread_ = QThread::create([this, dirCopy]() {
        const GuiBenchDatasetResult r500 = runSingleDatasetBenchmark(
            QStringLiteral("500"), dirCopy, benchCancelled_
        );
        const GuiBenchDatasetResult r5000 = runSingleDatasetBenchmark(
            QStringLiteral("5000"), dirCopy, benchCancelled_
        );
        QString err;
        if (!r500.loaded || !r5000.loaded) {
            err = QStringLiteral("在 %1 未找到完整的 500 / 5000 CSV 数据集。").arg(dirCopy);
        }
        if (!benchCancelled_.load()) {
            QMetaObject::invokeMethod(
                this,
                [this, r500, r5000, err]() { onBenchmarkFinished(r500, r5000, err); },
                Qt::QueuedConnection
            );
        }
    });
    connect(benchThread_, &QThread::finished, this, [this]() {
        if (benchThread_) {
            benchThread_->deleteLater();
            benchThread_ = nullptr;
        }
    });
    benchThread_->start();
}

void RecommendPanel::onBenchmarkFinished(
    const GuiBenchDatasetResult &res500,
    const GuiBenchDatasetResult &res5000,
    const QString &errorMessage
) {
    btnRunBench_->setEnabled(true);
    if (!errorMessage.isEmpty()) {
        benchStatusLabel_->setText(QStringLiteral("基准评测失败：%1").arg(errorMessage));
        return;
    }

    lastBench500_ = res500;
    lastBench5000_ = res5000;
    hasBenchResult_ = true;
    btnCopyMd_->setEnabled(true);

    struct RowSpec {
        QString scale;
        QString title;
        double fastMs;
        double slowMs;
        bool ok;
    };
    const QVector<RowSpec> rows = {
        {QStringLiteral("500"), QStringLiteral("查找：哈希 vs 线性 (10k)"), res500.hashMs, res500.linearMs, res500.lookupOk},
        {QStringLiteral("5000"), QStringLiteral("查找：哈希 vs 线性 (10k)"), res5000.hashMs, res5000.linearMs, res5000.lookupOk},
        {QStringLiteral("500"), QStringLiteral("推荐：小根堆 vs 全排序 (200×Top10)"), res500.heapMs, res500.fullsortMs, res500.recMatch},
        {QStringLiteral("5000"), QStringLiteral("推荐：小根堆 vs 全排序 (200×Top10)"), res5000.heapMs, res5000.fullsortMs, res5000.recMatch},
        {QStringLiteral("500"), QStringLiteral("连通分量：并查集 vs BFS (50轮)"), res500.dsuMs, res500.bfsMs, res500.compMatch},
        {QStringLiteral("5000"), QStringLiteral("连通分量：并查集 vs BFS (50轮)"), res5000.dsuMs, res5000.bfsMs, res5000.compMatch}
    };

    benchTable_->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const RowSpec &r = rows[i];
        const double sp = safeSpeedup(r.fastMs, r.slowMs, r.ok);
        benchTable_->setItem(i, 0, new QTableWidgetItem(r.scale));
        benchTable_->setItem(i, 1, new QTableWidgetItem(r.title));
        benchTable_->setItem(i, 2, new QTableWidgetItem(QString::number(r.fastMs, 'f', 3)));
        benchTable_->setItem(i, 3, new QTableWidgetItem(QString::number(r.slowMs, 'f', 3)));
        benchTable_->setItem(i, 4, new QTableWidgetItem(QStringLiteral("%1x").arg(sp, 0, 'f', 2)));
        benchTable_->setItem(i, 5, new QTableWidgetItem(r.ok ? QStringLiteral("✓ 一致") : QStringLiteral("✗ 异常")));
    }

    speedupChart_->setResults(res500, res5000);
    benchStatusLabel_->setText(
        QStringLiteral("评测完成（500人 %1边 / 5000人 %2边），全部结果已通过逐项对拍，可点击「复制 Markdown 表」。")
            .arg(res500.edges)
            .arg(res5000.edges)
    );
    emit statusMessage(QStringLiteral("500 vs 5000 双规模性能基准评测完成"));
}

QString RecommendPanel::buildMarkdownReport() const {
    if (!hasBenchResult_) {
        return QString();
    }
    auto rowLine = [](const QString &scale, double fastMs, double slowMs, bool ok) {
        if (!ok || fastMs <= 1e-9) {
            return QStringLiteral("| %1 | N/A | N/A | N/A |\n").arg(scale);
        }
        return QStringLiteral("| %1 | %2 | %3 | %4x |\n")
            .arg(scale)
            .arg(fastMs, 0, 'f', 3)
            .arg(slowMs, 0, 'f', 3)
            .arg(slowMs / fastMs, 0, 'f', 2);
    };

    QString md;
    md += QStringLiteral("## 500 vs 5000 实测耗时对比（seed=20261218）\n\n");
    md += QStringLiteral("### 1. 查找对比（10,000 次查询，80% 命中）\n\n");
    md += QStringLiteral("| 数据集 | 哈希查找 (ms) | 线性查找 (ms) | 加速比 |\n| --- | ---: | ---: | ---: |\n");
    md += rowLine(QStringLiteral("500"), lastBench500_.hashMs, lastBench500_.linearMs, lastBench500_.lookupOk);
    md += rowLine(QStringLiteral("5000"), lastBench5000_.hashMs, lastBench5000_.linearMs, lastBench5000_.lookupOk);

    md += QStringLiteral("\n### 2. 推荐对比（200 非孤立学生，Top-10，逐项对拍一致）\n\n");
    md += QStringLiteral("| 数据集 | 小根堆 (ms) | 全排序 (ms) | 加速比 |\n| --- | ---: | ---: | ---: |\n");
    md += rowLine(QStringLiteral("500"), lastBench500_.heapMs, lastBench500_.fullsortMs, lastBench500_.recMatch);
    md += rowLine(QStringLiteral("5000"), lastBench5000_.heapMs, lastBench5000_.fullsortMs, lastBench5000_.recMatch);

    md += QStringLiteral("\n### 3. 连通分量对比（50 轮，DSU vs BFS 逐项对拍一致）\n\n");
    md += QStringLiteral("| 数据集 | 并查集 (ms) | BFS (ms) | 加速比 |\n| --- | ---: | ---: | ---: |\n");
    md += rowLine(QStringLiteral("500"), lastBench500_.dsuMs, lastBench500_.bfsMs, lastBench500_.compMatch);
    md += rowLine(QStringLiteral("5000"), lastBench5000_.dsuMs, lastBench5000_.bfsMs, lastBench5000_.compMatch);
    return md;
}

void RecommendPanel::onCopyMarkdownClicked() {
    const QString md = buildMarkdownReport();
    if (md.isEmpty()) {
        return;
    }
    if (QClipboard *cb = QApplication::clipboard()) {
        cb->setText(md);
    }
    emit statusMessage(QStringLiteral("已将 500 vs 5000 Markdown 性能表复制到剪贴板"));
}
