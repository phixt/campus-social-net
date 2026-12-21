#include "AnalysisPanel.h"

#include "GraphCanvas.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSet>
#include <QSpinBox>
#include <QTableWidget>
#include <QTabWidget>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cstring>
#include <string>
#include <unordered_map>

namespace {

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

QTableWidget *createReadOnlyStudentTable(QWidget *parent) {
    auto *table = new QTableWidget(0, 4, parent);
    table->setHorizontalHeaderLabels({
        QStringLiteral("学号"),
        QStringLiteral("姓名"),
        QStringLiteral("专业"),
        QStringLiteral("好友数")
    });
    table->setSortingEnabled(false);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->verticalHeader()->setDefaultSectionSize(27);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    return table;
}

QComboBox *createSpeedCombo(QWidget *parent) {
    auto *combo = new QComboBox(parent);
    combo->addItem(QStringLiteral("慢速"), 320);
    combo->addItem(QStringLiteral("标准"), 140);
    combo->addItem(QStringLiteral("快速"), 45);
    combo->addItem(QStringLiteral("极速"), 18);
    combo->setCurrentIndex(1);
    return combo;
}

} // namespace

AnalysisPanel::AnalysisPanel(QWidget *parent) : QWidget(parent) {
    pathTimer_ = new QTimer(this);
    connect(pathTimer_, &QTimer::timeout, this, &AnalysisPanel::onPathTimerTick);

    waveTimer_ = new QTimer(this);
    connect(waveTimer_, &QTimer::timeout, this, &AnalysisPanel::onWaveTimerTick);

    setupUi();
}

void AnalysisPanel::setupUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);

    subTabs_ = new QTabWidget(this);
    subTabs_->addTab(createNeighborhoodTab(), QStringLiteral("1/2度好友"));
    subTabs_->addTab(createShortestPathTab(), QStringLiteral("最短链动画"));
    subTabs_->addTab(createComponentsTab(), QStringLiteral("连通分量"));
    subTabs_->addTab(createExtensionsTab(), QStringLiteral("传播与社群"));

    root->addWidget(subTabs_, 1);
}

QWidget *AnalysisPanel::createNeighborhoodTab() {
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    auto *inputRow = new QHBoxLayout();
    nbIdEdit_ = new QLineEdit(page);
    nbIdEdit_->setPlaceholderText(QStringLiteral("输入学生学号（如 S001）"));
    connect(nbIdEdit_, &QLineEdit::returnPressed, this, &AnalysisPanel::onQueryNeighborhoodClicked);
    inputRow->addWidget(nbIdEdit_, 1);

    auto *btnFill = new QPushButton(QStringLiteral("填入选中"), page);
    connect(btnFill, &QPushButton::clicked, this, [this]() {
        if (!currentSelectedId_.isEmpty()) {
            nbIdEdit_->setText(currentSelectedId_);
        }
    });
    inputRow->addWidget(btnFill);

    auto *btnQuery = new QPushButton(QStringLiteral("查询并高亮"), page);
    btnQuery->setProperty("variant", QStringLiteral("primary"));
    connect(btnQuery, &QPushButton::clicked, this, &AnalysisPanel::onQueryNeighborhoodClicked);
    inputRow->addWidget(btnQuery);
    layout->addLayout(inputRow);

    nbSummaryLabel_ = new QLabel(QStringLiteral("输入学号后查询其 1 度直接好友与 2 度潜在好友，并在画布分别用绿/橙色高亮。"), page);
    nbSummaryLabel_->setObjectName(QStringLiteral("mutedText"));
    nbSummaryLabel_->setWordWrap(true);
    layout->addWidget(nbSummaryLabel_);

    auto *lbl1 = new QLabel(QStringLiteral("1 度直接好友（绿色高亮）："), page);
    layout->addWidget(lbl1);
    firstDegreeTable_ = createReadOnlyStudentTable(page);
    connect(firstDegreeTable_, &QTableWidget::cellClicked, this, [this](int row, int) {
        if (auto *item = firstDegreeTable_->item(row, 0)) {
            emit studentFocusRequested(item->text());
        }
    });
    layout->addWidget(firstDegreeTable_, 1);

    auto *lbl2 = new QLabel(QStringLiteral("2 度好友（严格距离 = 2，橙色高亮）："), page);
    layout->addWidget(lbl2);
    secondDegreeTable_ = createReadOnlyStudentTable(page);
    connect(secondDegreeTable_, &QTableWidget::cellClicked, this, [this](int row, int) {
        if (auto *item = secondDegreeTable_->item(row, 0)) {
            emit studentFocusRequested(item->text());
        }
    });
    layout->addWidget(secondDegreeTable_, 1);

    return page;
}

QWidget *AnalysisPanel::createShortestPathTab() {
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    auto *row1 = new QHBoxLayout();
    pathSrcEdit_ = new QLineEdit(page);
    pathSrcEdit_->setPlaceholderText(QStringLiteral("起点学号（如 S001）"));
    row1->addWidget(pathSrcEdit_, 1);

    auto *btnFillSrc = new QPushButton(QStringLiteral("选中→起"), page);
    connect(btnFillSrc, &QPushButton::clicked, this, [this]() {
        if (!currentSelectedId_.isEmpty()) {
            pathSrcEdit_->setText(currentSelectedId_);
        }
    });
    row1->addWidget(btnFillSrc);
    layout->addLayout(row1);

    auto *row2 = new QHBoxLayout();
    pathDstEdit_ = new QLineEdit(page);
    pathDstEdit_->setPlaceholderText(QStringLiteral("终点学号（如 S010）"));
    connect(pathDstEdit_, &QLineEdit::returnPressed, this, &AnalysisPanel::onRunShortestPathClicked);
    row2->addWidget(pathDstEdit_, 1);

    auto *btnFillDst = new QPushButton(QStringLiteral("选中→终"), page);
    connect(btnFillDst, &QPushButton::clicked, this, [this]() {
        if (!currentSelectedId_.isEmpty()) {
            pathDstEdit_->setText(currentSelectedId_);
        }
    });
    row2->addWidget(btnFillDst);
    layout->addLayout(row2);

    auto *btnRun = new QPushButton(QStringLiteral("计算最短关系链（BFS + Trace 轨迹）"), page);
    btnRun->setProperty("variant", QStringLiteral("primary"));
    connect(btnRun, &QPushButton::clicked, this, &AnalysisPanel::onRunShortestPathClicked);
    layout->addWidget(btnRun);

    pathSummaryLabel_ = new QLabel(QStringLiteral("提示：右键画布节点可直接设为起点或终点。"), page);
    pathSummaryLabel_->setWordWrap(true);
    layout->addWidget(pathSummaryLabel_);

    pathText_ = new QTextEdit(page);
    pathText_->setReadOnly(true);
    pathText_->setMaximumHeight(110);
    pathText_->setPlaceholderText(QStringLiteral("最短关系链详情将显示在此处..."));
    layout->addWidget(pathText_);

    // Trace 动画回放控制区
    auto *animGroup = new QGroupBox(QStringLiteral("BFS 遍历与路径动画回放（SocialTrace + QTimer）"), page);
    auto *animLayout = new QVBoxLayout(animGroup);
    animLayout->setSpacing(6);

    pathProgress_ = new QProgressBar(animGroup);
    pathProgress_->setRange(0, 1);
    pathProgress_->setValue(0);
    animLayout->addWidget(pathProgress_);

    pathStepLabel_ = new QLabel(QStringLiteral("步骤：0 / 0"), animGroup);
    pathStepLabel_->setObjectName(QStringLiteral("mutedText"));
    animLayout->addWidget(pathStepLabel_);

    auto *ctrlRow = new QHBoxLayout();
    btnPathPlay_ = new QPushButton(QStringLiteral("播放"), animGroup);
    btnPathPlay_->setProperty("variant", QStringLiteral("primary"));
    btnPathPlay_->setEnabled(false);
    connect(btnPathPlay_, &QPushButton::clicked, this, &AnalysisPanel::onPathPlayToggle);
    ctrlRow->addWidget(btnPathPlay_);

    btnPathStep_ = new QPushButton(QStringLiteral("单步"), animGroup);
    btnPathStep_->setEnabled(false);
    connect(btnPathStep_, &QPushButton::clicked, this, &AnalysisPanel::onPathStepOnce);
    ctrlRow->addWidget(btnPathStep_);

    btnPathReset_ = new QPushButton(QStringLiteral("重置"), animGroup);
    btnPathReset_->setEnabled(false);
    connect(btnPathReset_, &QPushButton::clicked, this, &AnalysisPanel::onPathResetReplay);
    ctrlRow->addWidget(btnPathReset_);

    pathSpeedCombo_ = createSpeedCombo(animGroup);
    ctrlRow->addWidget(pathSpeedCombo_);
    animLayout->addLayout(ctrlRow);

    layout->addWidget(animGroup);
    layout->addStretch(1);
    return page;
}

QWidget *AnalysisPanel::createComponentsTab() {
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    auto *topRow = new QHBoxLayout();
    auto *btnAnalyze = new QPushButton(QStringLiteral("分析连通分量与孤立点"), page);
    btnAnalyze->setProperty("variant", QStringLiteral("primary"));
    connect(btnAnalyze, &QPushButton::clicked, this, &AnalysisPanel::onAnalyzeComponentsClicked);
    topRow->addWidget(btnAnalyze, 1);

    verifyBfsCheck_ = new QCheckBox(QStringLiteral("BFS 对拍核验"), page);
    verifyBfsCheck_->setChecked(true);
    topRow->addWidget(verifyBfsCheck_);
    layout->addLayout(topRow);

    compSummaryLabel_ = new QLabel(QStringLiteral("点击按钮调用并查集（路径压缩 + 按秩合并）统计全图连通结构。"), page);
    compSummaryLabel_->setWordWrap(true);
    layout->addWidget(compSummaryLabel_);

    compVerifyLabel_ = new QLabel(QString(), page);
    compVerifyLabel_->setWordWrap(true);
    layout->addWidget(compVerifyLabel_);

    auto *lblSizes = new QLabel(QStringLiteral("各连通分量顶点数分布（降序）："), page);
    layout->addWidget(lblSizes);

    compSizesText_ = new QTextEdit(page);
    compSizesText_->setReadOnly(true);
    compSizesText_->setMaximumHeight(80);
    layout->addWidget(compSizesText_);

    auto *lblIso = new QLabel(QStringLiteral("孤立学生列表（度数为 0，点击可定位）："), page);
    layout->addWidget(lblIso);

    isolatedTable_ = createReadOnlyStudentTable(page);
    connect(isolatedTable_, &QTableWidget::cellClicked, this, [this](int row, int) {
        if (auto *item = isolatedTable_->item(row, 0)) {
            emit studentFocusRequested(item->text());
        }
    });
    layout->addWidget(isolatedTable_, 1);

    return page;
}

QWidget *AnalysisPanel::createExtensionsTab() {
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(8);

    // 选做 1：消息传播模拟
    auto *waveGroup = new QGroupBox(QStringLiteral("选做 1：消息传播模拟（波次队列 + 扩散动画）"), page);
    auto *waveLayout = new QVBoxLayout(waveGroup);
    waveLayout->setSpacing(6);

    auto *srcRow = new QHBoxLayout();
    waveSrcEdit_ = new QLineEdit(waveGroup);
    waveSrcEdit_->setPlaceholderText(QStringLiteral("消息源学号（如 S001）"));
    srcRow->addWidget(waveSrcEdit_, 1);
    auto *btnFillWave = new QPushButton(QStringLiteral("填入选中"), waveGroup);
    connect(btnFillWave, &QPushButton::clicked, this, [this]() {
        if (!currentSelectedId_.isEmpty()) {
            waveSrcEdit_->setText(currentSelectedId_);
        }
    });
    srcRow->addWidget(btnFillWave);
    waveLayout->addLayout(srcRow);

    auto *paramRow = new QHBoxLayout();
    paramRow->addWidget(new QLabel(QStringLiteral("步数:"), waveGroup));
    waveStepsSpin_ = new QSpinBox(waveGroup);
    waveStepsSpin_->setRange(1, 12);
    waveStepsSpin_->setValue(4);
    paramRow->addWidget(waveStepsSpin_);

    paramRow->addWidget(new QLabel(QStringLiteral("概率:"), waveGroup));
    waveProbSpin_ = new QDoubleSpinBox(waveGroup);
    waveProbSpin_->setRange(0.05, 1.0);
    waveProbSpin_->setSingleStep(0.05);
    waveProbSpin_->setValue(0.65);
    paramRow->addWidget(waveProbSpin_);

    paramRow->addWidget(new QLabel(QStringLiteral("种子:"), waveGroup));
    waveSeedSpin_ = new QSpinBox(waveGroup);
    waveSeedSpin_->setRange(1, 999999);
    waveSeedSpin_->setValue(42);
    paramRow->addWidget(waveSeedSpin_);
    waveLayout->addLayout(paramRow);

    auto *btnRunWave = new QPushButton(QStringLiteral("模拟传播并生成动画"), waveGroup);
    btnRunWave->setProperty("variant", QStringLiteral("primary"));
    connect(btnRunWave, &QPushButton::clicked, this, &AnalysisPanel::onRunBroadcastClicked);
    waveLayout->addWidget(btnRunWave);

    waveSummaryLabel_ = new QLabel(QStringLiteral("设置源点与概率后点击模拟，可逐帧观看消息波次扩散。"), waveGroup);
    waveSummaryLabel_->setObjectName(QStringLiteral("mutedText"));
    waveSummaryLabel_->setWordWrap(true);
    waveLayout->addWidget(waveSummaryLabel_);

    waveProgress_ = new QProgressBar(waveGroup);
    waveProgress_->setRange(0, 1);
    waveProgress_->setValue(0);
    waveLayout->addWidget(waveProgress_);

    auto *waveCtrlRow = new QHBoxLayout();
    btnWavePlay_ = new QPushButton(QStringLiteral("播放"), waveGroup);
    btnWavePlay_->setEnabled(false);
    connect(btnWavePlay_, &QPushButton::clicked, this, &AnalysisPanel::onWavePlayToggle);
    waveCtrlRow->addWidget(btnWavePlay_);

    btnWaveStep_ = new QPushButton(QStringLiteral("单步"), waveGroup);
    btnWaveStep_->setEnabled(false);
    connect(btnWaveStep_, &QPushButton::clicked, this, &AnalysisPanel::onWaveStepOnce);
    waveCtrlRow->addWidget(btnWaveStep_);

    btnWaveReset_ = new QPushButton(QStringLiteral("重置"), waveGroup);
    btnWaveReset_->setEnabled(false);
    connect(btnWaveReset_, &QPushButton::clicked, this, &AnalysisPanel::onWaveResetReplay);
    waveCtrlRow->addWidget(btnWaveReset_);

    waveSpeedCombo_ = createSpeedCombo(waveGroup);
    waveCtrlRow->addWidget(waveSpeedCombo_);
    waveLayout->addLayout(waveCtrlRow);

    layout->addWidget(waveGroup);

    // 选做 2：LPA 社群划分
    auto *lpaGroup = new QGroupBox(QStringLiteral("选做 2：LPA 标签传播社群划分"), page);
    auto *lpaLayout = new QVBoxLayout(lpaGroup);
    lpaLayout->setSpacing(6);

    auto *lpaRow = new QHBoxLayout();
    lpaRow->addWidget(new QLabel(QStringLiteral("最大迭代:"), lpaGroup));
    lpaIterSpin_ = new QSpinBox(lpaGroup);
    lpaIterSpin_->setRange(1, 100);
    lpaIterSpin_->setValue(20);
    lpaRow->addWidget(lpaIterSpin_);

    auto *btnLpa = new QPushButton(QStringLiteral("划分社群并着色"), lpaGroup);
    btnLpa->setProperty("variant", QStringLiteral("primary"));
    connect(btnLpa, &QPushButton::clicked, this, &AnalysisPanel::onDetectCommunitiesClicked);
    lpaRow->addWidget(btnLpa, 1);

    auto *btnClearLpa = new QPushButton(QStringLiteral("清除着色"), lpaGroup);
    connect(btnClearLpa, &QPushButton::clicked, this, &AnalysisPanel::onClearCommunityColorClicked);
    lpaRow->addWidget(btnClearLpa);
    lpaLayout->addLayout(lpaRow);

    lpaSummaryLabel_ = new QLabel(QStringLiteral("运行后将在画布按 community_id 区分着色，并列出社群分布。"), lpaGroup);
    lpaSummaryLabel_->setObjectName(QStringLiteral("mutedText"));
    lpaSummaryLabel_->setWordWrap(true);
    lpaLayout->addWidget(lpaSummaryLabel_);

    lpaTable_ = new QTableWidget(0, 2, lpaGroup);
    lpaTable_->setHorizontalHeaderLabels({QStringLiteral("社群 ID"), QStringLiteral("成员人数")});
    lpaTable_->setSortingEnabled(false);
    lpaTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lpaTable_->setAlternatingRowColors(true);
    lpaTable_->verticalHeader()->setVisible(false);
    lpaTable_->verticalHeader()->setDefaultSectionSize(27);
    lpaTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    lpaTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    lpaLayout->addWidget(lpaTable_, 1);

    layout->addWidget(lpaGroup, 1);
    return page;
}

void AnalysisPanel::setEngine(SocialEngine *engine) {
    engine_ = engine;
}

void AnalysisPanel::setGraphCanvas(GraphCanvas *canvas) {
    canvas_ = canvas;
}

void AnalysisPanel::setSelectedStudentId(const QString &studentId) {
    currentSelectedId_ = studentId;
    if (!studentId.isEmpty()) {
        if (nbIdEdit_->text().trimmed().isEmpty()) {
            nbIdEdit_->setText(studentId);
        }
        if (waveSrcEdit_->text().trimmed().isEmpty()) {
            waveSrcEdit_->setText(studentId);
        }
    }
}

void AnalysisPanel::onDatasetReset() {
    stopAllAnimations();
    pathTrace_.reset();
    waveTrace_.reset();
    currentPathIds_.clear();
    pathCursor_ = 0;
    waveCursor_ = 0;

    firstDegreeTable_->setRowCount(0);
    secondDegreeTable_->setRowCount(0);
    pathText_->clear();
    pathProgress_->setRange(0, 1);
    pathProgress_->setValue(0);
    pathStepLabel_->setText(QStringLiteral("步骤：0 / 0"));
    btnPathPlay_->setEnabled(false);
    btnPathStep_->setEnabled(false);
    btnPathReset_->setEnabled(false);

    compSummaryLabel_->setText(QStringLiteral("数据集已更新，请点击按钮重新统计连通分量。"));
    compVerifyLabel_->clear();
    compSizesText_->clear();
    isolatedTable_->setRowCount(0);

    waveProgress_->setRange(0, 1);
    waveProgress_->setValue(0);
    btnWavePlay_->setEnabled(false);
    btnWaveStep_->setEnabled(false);
    btnWaveReset_->setEnabled(false);
    lpaTable_->setRowCount(0);
}

void AnalysisPanel::stopAllAnimations() {
    if (pathTimer_->isActive()) {
        pathTimer_->stop();
        btnPathPlay_->setText(QStringLiteral("播放"));
    }
    if (waveTimer_->isActive()) {
        waveTimer_->stop();
        btnWavePlay_->setText(QStringLiteral("播放"));
    }
}

void AnalysisPanel::queryNeighborhoodFor(const QString &studentId) {
    nbIdEdit_->setText(studentId);
    subTabs_->setCurrentIndex(0);
    onQueryNeighborhoodClicked();
}

void AnalysisPanel::setPathSource(const QString &studentId) {
    pathSrcEdit_->setText(studentId);
    subTabs_->setCurrentIndex(1);
}

void AnalysisPanel::setPathTarget(const QString &studentId) {
    pathDstEdit_->setText(studentId);
    subTabs_->setCurrentIndex(1);
}

void AnalysisPanel::populateStudentTable(
    QTableWidget *table,
    const SocialStudent *items,
    size_t count
) {
    table->setRowCount(static_cast<int>(count));
    for (size_t i = 0; i < count; ++i) {
        const int r = static_cast<int>(i);
        table->setItem(r, 0, new QTableWidgetItem(social_gui::fromUtf8(items[i].id)));
        table->setItem(r, 1, new QTableWidgetItem(social_gui::fromUtf8(items[i].name)));
        table->setItem(r, 2, new QTableWidgetItem(social_gui::fromUtf8(items[i].major)));
        table->setItem(r, 3, new QTableWidgetItem(QString::number(items[i].degree)));
    }
}

void AnalysisPanel::onQueryNeighborhoodClicked() {
    if (!engine_) {
        return;
    }
    const QString id = nbIdEdit_->text().trimmed();
    if (id.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请输入要查询的学生学号。"));
        return;
    }

    stopAllAnimations();
    const QByteArray bytes = id.toUtf8();
    social_gui::StudentListGuard f1;
    social_gui::StudentListGuard f2;

    const SocialStatus st1 = social_get_friends(engine_, bytes.constData(), f1.ptr());
    if (st1 != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("查询失败"),
            QStringLiteral("无法查询 %1 的好友：%2").arg(id, social_gui::statusText(st1))
        );
        return;
    }
    const SocialStatus st2 = social_get_second_degree_friends(engine_, bytes.constData(), f2.ptr());
    if (st2 != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("查询失败"),
            QStringLiteral("无法查询 %1 的二度好友：%2").arg(id, social_gui::statusText(st2))
        );
        return;
    }

    populateStudentTable(firstDegreeTable_, f1->items, f1->count);
    const size_t shown2 = std::min<size_t>(f2->count, 300);
    populateStudentTable(secondDegreeTable_, f2->items, shown2);

    nbSummaryLabel_->setText(
        f2->count > shown2
            ? QStringLiteral("学生 %1：1 度好友 %2 人，2 度好友 %3 人（表格展示前 %4 人）")
                  .arg(id)
                  .arg(f1->count)
                  .arg(f2->count)
                  .arg(shown2)
            : QStringLiteral("学生 %1：1 度好友 %2 人，2 度好友 %3 人")
                  .arg(id)
                  .arg(f1->count)
                  .arg(f2->count)
    );

    if (canvas_) {
        QSet<QString> s1;
        for (size_t i = 0; i < f1->count; ++i) {
            s1.insert(social_gui::fromUtf8(f1->items[i].id));
        }
        QSet<QString> s2;
        for (size_t i = 0; i < f2->count; ++i) {
            s2.insert(social_gui::fromUtf8(f2->items[i].id));
        }
        canvas_->focusStudent(id, true);
        canvas_->setFriendHighlights(id, s1, s2);
    }

    emit statusMessage(
        QStringLiteral("已查询 %1 的 1/2 度好友（1度 %2 人，2度 %3 人）")
            .arg(id)
            .arg(f1->count)
            .arg(f2->count)
    );
}

void AnalysisPanel::onRunShortestPathClicked() {
    if (!engine_) {
        return;
    }
    const QString src = pathSrcEdit_->text().trimmed();
    const QString dst = pathDstEdit_->text().trimmed();
    if (src.isEmpty() || dst.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请填写起点与终点学号。"));
        return;
    }

    stopAllAnimations();
    pathTrace_.reset();
    currentPathIds_.clear();
    pathCursor_ = 0;

    social_gui::PathResultGuard pathRes;
    const QByteArray bSrc = src.toUtf8();
    const QByteArray bDst = dst.toUtf8();
    const SocialStatus st = social_shortest_path(
        engine_, bSrc.constData(), bDst.constData(), pathRes.ptr(), pathTrace_.ptr()
    );
    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("最短关系链查询失败"),
            QStringLiteral("查询失败：%1").arg(social_gui::statusText(st))
        );
        return;
    }

    if (!pathRes->reachable) {
        pathSummaryLabel_->setText(
            QStringLiteral("<b>不可达</b>：%1 与 %2 位于不同连通分量（hops = -1），BFS 共探索 %3 步。")
                .arg(src, dst)
                .arg(pathTrace_->count)
        );
        pathText_->setPlainText(QStringLiteral("两人之间不存在社交路径。"));
    } else {
        QStringList chainParts;
        for (size_t i = 0; i < pathRes->node_count; ++i) {
            const QString nid = social_gui::fromUtf8(pathRes->nodes[i].id);
            const QString nname = social_gui::fromUtf8(pathRes->nodes[i].name);
            currentPathIds_.push_back(nid);
            chainParts.push_back(QStringLiteral("%1(%2)").arg(nid, nname));
        }
        pathSummaryLabel_->setText(
            QStringLiteral("<b>可达</b>：最短跳数 <b>%1</b> 跳（经过 %2 人），Trace 轨迹共 %3 步。")
                .arg(pathRes->hops)
                .arg(pathRes->node_count)
                .arg(pathTrace_->count)
        );
        pathText_->setPlainText(chainParts.join(QStringLiteral("  →  ")));
    }

    if (canvas_) {
        canvas_->clearHighlights();
        // 大规模 Ego 视图下将路径全部节点纳入画布，保证逐帧动画与最终红线完整可见
        canvas_->focusOnSubgraphNodes(src, currentPathIds_, 1);
        if (!currentPathIds_.isEmpty()) {
            canvas_->setPathHighlight(currentPathIds_);
        }
    }

    const bool hasTrace = pathTrace_->count > 0;
    pathProgress_->setRange(0, hasTrace ? static_cast<int>(pathTrace_->count) : 1);
    pathProgress_->setValue(hasTrace ? static_cast<int>(pathTrace_->count) : 0);
    pathStepLabel_->setText(
        QStringLiteral("步骤：%1 / %2（点击「播放」可从头逐帧回放 BFS 探索与路径点亮）")
            .arg(pathTrace_->count)
            .arg(pathTrace_->count)
    );
    btnPathPlay_->setEnabled(hasTrace);
    btnPathStep_->setEnabled(hasTrace);
    btnPathReset_->setEnabled(hasTrace);
    pathCursor_ = pathTrace_->count;

    emit statusMessage(
        pathRes->reachable
            ? QStringLiteral("最短关系链 %1 → %2：%3 跳").arg(src, dst).arg(pathRes->hops)
            : QStringLiteral("%1 与 %2 不可达").arg(src, dst)
    );
}

void AnalysisPanel::applyPathTraceStep(size_t index) {
    if (!canvas_ || index >= pathTrace_->count) {
        return;
    }
    const SocialTraceStep &step = pathTrace_->steps[index];
    const QString fromId = social_gui::fromUtf8(step.from_id);
    const QString toId = social_gui::fromUtf8(step.to_id);
    if (step.kind == SOCIAL_TRACE_TRAVERSE_EDGE) {
        canvas_->addTraceEdge(fromId, toId, false);
    } else if (step.kind == SOCIAL_TRACE_PATH_NODE) {
        canvas_->addTraceNode(fromId, step.depth, true);
        // 到达最后一步时把完整路径高亮边一并标红
        if (index + 1 >= pathTrace_->count && !currentPathIds_.isEmpty()) {
            canvas_->setPathHighlight(currentPathIds_);
        }
    }
}

void AnalysisPanel::onPathPlayToggle() {
    if (pathTrace_->count == 0) {
        return;
    }
    if (pathTimer_->isActive()) {
        pathTimer_->stop();
        btnPathPlay_->setText(QStringLiteral("继续"));
        return;
    }
    stopAllAnimations();
    if (pathCursor_ >= pathTrace_->count) {
        onPathResetReplay();
    }
    btnPathPlay_->setText(QStringLiteral("暂停"));
    pathTimer_->start(intervalForSpeedCombo(pathSpeedCombo_));
}

void AnalysisPanel::onPathStepOnce() {
    if (pathTrace_->count == 0) {
        return;
    }
    if (pathTimer_->isActive()) {
        pathTimer_->stop();
        btnPathPlay_->setText(QStringLiteral("继续"));
    }
    if (pathCursor_ >= pathTrace_->count) {
        onPathResetReplay();
    }
    applyPathTraceStep(pathCursor_++);
    pathProgress_->setValue(static_cast<int>(pathCursor_));
    pathStepLabel_->setText(
        QStringLiteral("步骤：%1 / %2").arg(pathCursor_).arg(pathTrace_->count)
    );
}

void AnalysisPanel::onPathResetReplay() {
    if (pathTimer_->isActive()) {
        pathTimer_->stop();
    }
    btnPathPlay_->setText(QStringLiteral("播放"));
    pathCursor_ = 0;
    if (canvas_) {
        canvas_->clearTraceOverlay();
    }
    pathProgress_->setValue(0);
    pathStepLabel_->setText(QStringLiteral("步骤：0 / %1").arg(pathTrace_->count));
}

void AnalysisPanel::onPathTimerTick() {
    if (pathCursor_ >= pathTrace_->count) {
        pathTimer_->stop();
        btnPathPlay_->setText(QStringLiteral("重播"));
        if (canvas_ && !currentPathIds_.isEmpty()) {
            canvas_->setPathHighlight(currentPathIds_);
        }
        return;
    }

    // 当 5000 人图上 BFS 探索步数很多时，自动批量推进保证动画流畅在数秒内完成
    const size_t total = pathTrace_->count;
    const size_t batch = (total > 300) ? std::max<size_t>(1, total / 120) : 1;
    for (size_t k = 0; k < batch && pathCursor_ < total; ++k) {
        applyPathTraceStep(pathCursor_++);
    }
    pathProgress_->setValue(static_cast<int>(pathCursor_));
    pathStepLabel_->setText(QStringLiteral("步骤：%1 / %2").arg(pathCursor_).arg(total));
    pathTimer_->setInterval(intervalForSpeedCombo(pathSpeedCombo_));
}

void AnalysisPanel::onAnalyzeComponentsClicked() {
    if (!engine_) {
        return;
    }

    social_gui::ComponentStatsGuard dsuStats;
    const SocialStatus st = social_analyze_components(engine_, dsuStats.ptr());
    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("连通分量统计失败"),
            QStringLiteral("错误：%1").arg(social_gui::statusText(st))
        );
        return;
    }

    compSummaryLabel_->setText(
        QStringLiteral("连通分量总数：<b>%1</b> &nbsp;|&nbsp; 最大分量顶点数：<b>%2</b> &nbsp;|&nbsp; 孤立点：<b>%3</b>")
            .arg(dsuStats->component_count)
            .arg(dsuStats->largest_component)
            .arg(dsuStats->isolated_count)
    );

    if (verifyBfsCheck_->isChecked()) {
        social_gui::ComponentStatsGuard bfsStats;
        const SocialStatus stBfs = social_analyze_components_bfs(engine_, bfsStats.ptr());
        if (stBfs == SOCIAL_OK && componentStatsEqual(dsuStats.ref(), bfsStats.ref())) {
            compVerifyLabel_->setText(
                QStringLiteral("<span style='color:#059669;font-weight:600;'>✓ 并查集与 BFS 对拍核验通过：全字段 100% 一致</span>")
            );
        } else {
            compVerifyLabel_->setText(
                QStringLiteral("<span style='color:#DC2626;font-weight:600;'>✗ 对拍异常（BFS 状态：%1）</span>")
                    .arg(social_gui::statusText(stBfs))
            );
        }
    } else {
        compVerifyLabel_->setText(QStringLiteral("未开启 BFS 对拍（仅运行并查集）。"));
    }

    QStringList sizeTokens;
    const size_t maxDisplay = std::min<size_t>(dsuStats->component_sizes_len, 40);
    for (size_t i = 0; i < maxDisplay; ++i) {
        sizeTokens.push_back(QString::number(dsuStats->component_sizes[i]));
    }
    if (dsuStats->component_sizes_len > maxDisplay) {
        sizeTokens.push_back(
            QStringLiteral("...（余 %1 个）").arg(dsuStats->component_sizes_len - maxDisplay)
        );
    }
    compSizesText_->setPlainText(
        sizeTokens.isEmpty() ? QStringLiteral("（空图）")
                             : (QStringLiteral("[ ") + sizeTokens.join(QStringLiteral(", ")) + QStringLiteral(" ]"))
    );

    populateStudentTable(
        isolatedTable_, dsuStats->isolated_students, dsuStats->isolated_students_len
    );
    emit statusMessage(
        QStringLiteral("连通分量统计完成：共 %1 个分量，最大 %2 人，孤立点 %3 人")
            .arg(dsuStats->component_count)
            .arg(dsuStats->largest_component)
            .arg(dsuStats->isolated_count)
    );
}

void AnalysisPanel::onRunBroadcastClicked() {
    if (!engine_) {
        return;
    }
    const QString src = waveSrcEdit_->text().trimmed();
    if (src.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请输入消息传播源点学号。"));
        return;
    }

    stopAllAnimations();
    waveTrace_.reset();
    waveCursor_ = 0;
    waveSrcId_ = src;

    const QByteArray bSrc = src.toUtf8();
    const SocialStatus st = social_simulate_broadcast(
        engine_,
        bSrc.constData(),
        waveStepsSpin_->value(),
        waveProbSpin_->value(),
        static_cast<unsigned int>(waveSeedSpin_->value()),
        waveTrace_.ptr()
    );
    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("消息传播模拟失败"),
            QStringLiteral("模拟失败：%1").arg(social_gui::statusText(st))
        );
        return;
    }

    size_t totalStu = 0;
    size_t totalEdges = 0;
    social_engine_stats(engine_, &totalStu, &totalEdges);
    const size_t reached = waveTrace_->count + 1; // 含源点本身
    const double ratio = totalStu > 0 ? (100.0 * static_cast<double>(reached) / static_cast<double>(totalStu)) : 0.0;

    waveSummaryLabel_->setText(
        QStringLiteral("源点 %1 在 %2 步内共触达 <b>%3</b> 人（覆盖率 %4%，传播边 %5 条）。")
            .arg(src)
            .arg(waveStepsSpin_->value())
            .arg(reached)
            .arg(ratio, 0, 'f', 1)
            .arg(waveTrace_->count)
    );

    if (canvas_) {
        QVector<QString> extras;
        const size_t limit = std::min<size_t>(waveTrace_->count, 160);
        extras.reserve(static_cast<int>(limit) + 1);
        extras.push_back(src);
        for (size_t i = 0; i < limit; ++i) {
            extras.push_back(social_gui::fromUtf8(waveTrace_->steps[i].to_id));
        }
        canvas_->clearHighlights();
        canvas_->focusOnSubgraphNodes(src, extras, 1);
        canvas_->addTraceNode(src, 0, false);
    }

    const bool hasSteps = waveTrace_->count > 0;
    waveProgress_->setRange(0, hasSteps ? static_cast<int>(waveTrace_->count) : 1);
    waveProgress_->setValue(0);
    btnWavePlay_->setEnabled(hasSteps);
    btnWaveStep_->setEnabled(hasSteps);
    btnWaveReset_->setEnabled(hasSteps);

    if (hasSteps) {
        onWavePlayToggle();
    }
    emit statusMessage(
        QStringLiteral("消息传播模拟完成：源点 %1 共触达 %2 人").arg(src).arg(reached)
    );
}

void AnalysisPanel::applyWaveTraceStep(size_t index) {
    if (!canvas_ || index >= waveTrace_->count) {
        return;
    }
    const SocialTraceStep &step = waveTrace_->steps[index];
    const QString fromId = social_gui::fromUtf8(step.from_id);
    const QString toId = social_gui::fromUtf8(step.to_id);
    canvas_->addTraceEdge(fromId, toId, true);
    canvas_->addTraceNode(toId, step.depth, false);
}

void AnalysisPanel::onWavePlayToggle() {
    if (waveTrace_->count == 0) {
        return;
    }
    if (waveTimer_->isActive()) {
        waveTimer_->stop();
        btnWavePlay_->setText(QStringLiteral("继续"));
        return;
    }
    stopAllAnimations();
    if (waveCursor_ >= waveTrace_->count) {
        onWaveResetReplay();
    }
    btnWavePlay_->setText(QStringLiteral("暂停"));
    waveTimer_->start(intervalForSpeedCombo(waveSpeedCombo_));
}

void AnalysisPanel::onWaveStepOnce() {
    if (waveTrace_->count == 0) {
        return;
    }
    if (waveTimer_->isActive()) {
        waveTimer_->stop();
        btnWavePlay_->setText(QStringLiteral("继续"));
    }
    if (waveCursor_ >= waveTrace_->count) {
        onWaveResetReplay();
    }
    applyWaveTraceStep(waveCursor_++);
    waveProgress_->setValue(static_cast<int>(waveCursor_));
}

void AnalysisPanel::onWaveResetReplay() {
    if (waveTimer_->isActive()) {
        waveTimer_->stop();
    }
    btnWavePlay_->setText(QStringLiteral("播放"));
    waveCursor_ = 0;
    if (canvas_) {
        canvas_->clearTraceOverlay();
        if (!waveSrcId_.isEmpty()) {
            canvas_->addTraceNode(waveSrcId_, 0, false);
        }
    }
    waveProgress_->setValue(0);
}

void AnalysisPanel::onWaveTimerTick() {
    if (waveCursor_ >= waveTrace_->count) {
        waveTimer_->stop();
        btnWavePlay_->setText(QStringLiteral("重播"));
        return;
    }

    const size_t total = waveTrace_->count;
    const size_t batch = (total > 200) ? std::max<size_t>(1, total / 80) : 1;
    for (size_t k = 0; k < batch && waveCursor_ < total; ++k) {
        applyWaveTraceStep(waveCursor_++);
    }
    waveProgress_->setValue(static_cast<int>(waveCursor_));
    waveTimer_->setInterval(intervalForSpeedCombo(waveSpeedCombo_));
}

void AnalysisPanel::onDetectCommunitiesClicked() {
    if (!engine_) {
        return;
    }

    social_gui::CommunityResultGuard res;
    const SocialStatus st = social_detect_communities(engine_, lpaIterSpin_->value(), res.ptr());
    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("社群划分失败"),
            QStringLiteral("LPA 社群划分失败：%1").arg(social_gui::statusText(st))
        );
        return;
    }

    std::unordered_map<std::string, int> colorMap;
    QVector<size_t> counts(static_cast<int>(res->community_count), 0);
    for (size_t i = 0; i < res->count; ++i) {
        const int cid = res->items[i].community_id;
        colorMap[std::string(res->items[i].student_id)] = cid;
        if (cid >= 0 && cid < counts.size()) {
            counts[cid]++;
        }
    }

    lpaSummaryLabel_->setText(
        QStringLiteral("LPA 划分完成：共识别 <b>%1</b> 个社群（覆盖 %2 名学生），已在画布同步着色。")
            .arg(res->community_count)
            .arg(res->count)
    );

    const int shown = std::min<int>(counts.size(), 100);
    lpaTable_->setRowCount(shown);
    for (int cid = 0; cid < shown; ++cid) {
        lpaTable_->setItem(cid, 0, new QTableWidgetItem(QStringLiteral("社群 #%1").arg(cid)));
        lpaTable_->setItem(cid, 1, new QTableWidgetItem(QString::number(counts[cid])));
    }

    if (canvas_) {
        canvas_->setCommunityColoring(colorMap);
    }
    emit statusMessage(QStringLiteral("LPA 社群划分完成：共 %1 个社群").arg(res->community_count));
}

void AnalysisPanel::onClearCommunityColorClicked() {
    if (canvas_) {
        canvas_->clearCommunityColoring();
    }
    emit statusMessage(QStringLiteral("已清除社群着色"));
}

int AnalysisPanel::intervalForSpeedCombo(const QComboBox *combo) const {
    return combo ? combo->currentData().toInt() : 140;
}
