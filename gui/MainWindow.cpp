#include "MainWindow.h"

#include "AnalysisPanel.h"
#include "DataPanel.h"
#include "GraphCanvas.h"
#include "RecommendPanel.h"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSplitter>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolBar>
#include <QVBoxLayout>

namespace {

QString formatImportReport(const QString &label, const SocialImportReport &rep) {
    return QStringLiteral(
               "数据集：%1\n"
               "• 成功导入学生：%2\n"
               "• 跳过无效/重复学生：%3\n"
               "• 成功导入无向边：%4\n"
               "• 跳过自环边：%5\n"
               "• 跳过重复边：%6\n"
               "• 跳过悬空边：%7")
        .arg(label)
        .arg(rep.students_loaded)
        .arg(rep.students_skipped)
        .arg(rep.edges_loaded)
        .arg(rep.edges_skipped_self_loop)
        .arg(rep.edges_skipped_duplicate)
        .arg(rep.edges_skipped_dangling);
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      engine_(social_engine_create()),
      currentDatasetLabel_(QStringLiteral("空数据集")) {
    setWindowTitle(QStringLiteral("校园社交网络分析与好友推荐系统"));
    resize(1420, 880);
    setMinimumSize(1100, 720);

    setupMenuBar();
    setupToolBar();
    setupCentralLayout();
    setupStatusBar();

    if (!engine_) {
        QMessageBox::critical(
            this,
            QStringLiteral("引擎初始化失败"),
            QStringLiteral("无法创建纯 C 社交网络核心引擎（social_engine_create 返回空指针）。")
        );
        return;
    }

    graphCanvas_->setEngine(engine_.get());
    dataPanel_->setEngine(engine_.get());
    analysisPanel_->setEngine(engine_.get());
    analysisPanel_->setGraphCanvas(graphCanvas_);
    recommendPanel_->setEngine(engine_.get());
    recommendPanel_->setGraphCanvas(graphCanvas_);
    recommendPanel_->setDataDirectory(dataDirectory());

    // 启动时若检测到内置 tiny 冒烟数据集，自动载入便于开箱体验
    const QDir dir(dataDirectory());
    if (dir.exists(QStringLiteral("students_tiny.csv")) &&
        dir.exists(QStringLiteral("edges_tiny.csv"))) {
        loadPresetDataset(QStringLiteral("tiny"));
    } else {
        refreshAllViews(QStringLiteral("核心引擎就绪，请加载数据集"));
    }
}

QString MainWindow::dataDirectory() const {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        // 优先使用可执行文件同级 data/，保证独立绿色发布包完全自包含
        appDir + QStringLiteral("/data"),
        QDir::currentPath() + QStringLiteral("/data"),
        QDir(appDir + QStringLiteral("/../data")).canonicalPath(),
        QDir(appDir + QStringLiteral("/../../data")).canonicalPath(),
#ifdef SOCIAL_DATA_DIR
        QString::fromUtf8(SOCIAL_DATA_DIR)
#endif
    };

    for (const QString &path : candidates) {
        if (!path.isEmpty() && QFileInfo::exists(path + QStringLiteral("/students_tiny.csv"))) {
            return path;
        }
    }
    return QDir::currentPath();
}

void MainWindow::setupMenuBar() {
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("文件(&F)"));

    QAction *actTiny = fileMenu->addAction(QStringLiteral("加载 Tiny 冒烟集 (14人)"));
    connect(actTiny, &QAction::triggered, this, &MainWindow::onQuickLoadTiny);

    QAction *act500 = fileMenu->addAction(QStringLiteral("加载 500人 标准集"));
    connect(act500, &QAction::triggered, this, &MainWindow::onQuickLoad500);

    QAction *act5000 = fileMenu->addAction(QStringLiteral("加载 5000人 规模集"));
    connect(act5000, &QAction::triggered, this, &MainWindow::onQuickLoad5000);

    fileMenu->addSeparator();

    QAction *actImport = fileMenu->addAction(QStringLiteral("导入自定义 CSV..."));
    connect(actImport, &QAction::triggered, this, &MainWindow::onImportCsvDialog);

    QAction *actExport = fileMenu->addAction(QStringLiteral("导出当前数据为 CSV..."));
    connect(actExport, &QAction::triggered, this, &MainWindow::onExportCsvDialog);

    QAction *actClear = fileMenu->addAction(QStringLiteral("清空当前图数据"));
    connect(actClear, &QAction::triggered, this, &MainWindow::onClearEngine);

    fileMenu->addSeparator();

    QAction *actExit = fileMenu->addAction(QStringLiteral("退出"));
    connect(actExit, &QAction::triggered, this, &QWidget::close);

    QMenu *helpMenu = menuBar()->addMenu(QStringLiteral("帮助(&H)"));
    QAction *actAbout = helpMenu->addAction(QStringLiteral("关于系统与分层架构"));
    connect(actAbout, &QAction::triggered, this, &MainWindow::onShowAboutDialog);
}

void MainWindow::setupToolBar() {
    auto *toolbar = addToolBar(QStringLiteral("主工具栏"));
    toolbar->setMovable(false);
    toolbar->setFloatable(false);
    toolbar->setObjectName(QStringLiteral("mainToolBar"));

    auto *titleLbl = new QLabel(QStringLiteral("  快速载入："), this);
    titleLbl->setObjectName(QStringLiteral("toolbarHint"));
    toolbar->addWidget(titleLbl);

    auto *btnTiny = new QPushButton(QStringLiteral("Tiny (14人)"), this);
    connect(btnTiny, &QPushButton::clicked, this, &MainWindow::onQuickLoadTiny);
    toolbar->addWidget(btnTiny);

    auto *btn500 = new QPushButton(QStringLiteral("500人 标准集"), this);
    connect(btn500, &QPushButton::clicked, this, &MainWindow::onQuickLoad500);
    toolbar->addWidget(btn500);

    auto *btn5000 = new QPushButton(QStringLiteral("5000人 规模集"), this);
    connect(btn5000, &QPushButton::clicked, this, &MainWindow::onQuickLoad5000);
    toolbar->addWidget(btn5000);

    toolbar->addSeparator();

    auto *btnImport = new QPushButton(QStringLiteral("导入 CSV"), this);
    btnImport->setProperty("variant", QStringLiteral("primary"));
    connect(btnImport, &QPushButton::clicked, this, &MainWindow::onImportCsvDialog);
    toolbar->addWidget(btnImport);

    auto *btnExport = new QPushButton(QStringLiteral("导出 CSV"), this);
    connect(btnExport, &QPushButton::clicked, this, &MainWindow::onExportCsvDialog);
    toolbar->addWidget(btnExport);

    auto *btnClear = new QPushButton(QStringLiteral("清空"), this);
    btnClear->setProperty("variant", QStringLiteral("danger"));
    connect(btnClear, &QPushButton::clicked, this, &MainWindow::onClearEngine);
    toolbar->addWidget(btnClear);

    auto *spacer = new QWidget(this);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);

    datasetBadgeLabel_ = new QLabel(QStringLiteral("当前：未加载"), this);
    datasetBadgeLabel_->setObjectName(QStringLiteral("datasetBadge"));
    toolbar->addWidget(datasetBadgeLabel_);
}

void MainWindow::setupCentralLayout() {
    auto *central = new QWidget(this);
    auto *rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(10, 8, 10, 8);
    rootLayout->setSpacing(8);

    auto *splitter = new QSplitter(Qt::Horizontal, central);
    splitter->setChildrenCollapsible(false);

    // 左侧：关系图画布 + 底部选中节点详情摘要条
    auto *leftContainer = new QWidget(splitter);
    auto *leftLayout = new QVBoxLayout(leftContainer);
    leftLayout->setContentsMargins(0, 0, 4, 0);
    leftLayout->setSpacing(8);

    graphCanvas_ = new GraphCanvas(leftContainer);
    connect(graphCanvas_, &GraphCanvas::studentSelected, this, &MainWindow::onStudentSelected);
    connect(graphCanvas_, &GraphCanvas::requestHighlightNeighborhood,
            this, &MainWindow::onHighlightStudentNeighborhood);
    connect(graphCanvas_, &GraphCanvas::requestSetPathSource, this, [this](const QString &id) {
        if (analysisPanel_) {
            rightTabs_->setCurrentWidget(analysisPanel_);
            analysisPanel_->setPathSource(id);
        }
    });
    connect(graphCanvas_, &GraphCanvas::requestSetPathTarget, this, [this](const QString &id) {
        if (analysisPanel_) {
            rightTabs_->setCurrentWidget(analysisPanel_);
            analysisPanel_->setPathTarget(id);
        }
    });
    connect(graphCanvas_, &GraphCanvas::requestShowRecommend, this, [this](const QString &id) {
        if (recommendPanel_) {
            rightTabs_->setCurrentWidget(recommendPanel_);
            recommendPanel_->recommendForStudent(id);
        }
    });
    connect(graphCanvas_, &GraphCanvas::viewSummaryChanged, this, [this](const QString &summary) {
        if (modeStatusLabel_) {
            modeStatusLabel_->setText(summary);
        }
    });
    leftLayout->addWidget(graphCanvas_, 1);

    auto *selectionCard = new QFrame(leftContainer);
    selectionCard->setObjectName(QStringLiteral("selectionCard"));
    auto *selLayout = new QHBoxLayout(selectionCard);
    selLayout->setContentsMargins(12, 8, 12, 8);
    selLayout->setSpacing(8);

    selectionCardLabel_ = new QLabel(
        QStringLiteral("未选中学生节点。提示：点击画布中的节点可查看详情与快捷操作。"),
        selectionCard
    );
    selectionCardLabel_->setWordWrap(true);
    selLayout->addWidget(selectionCardLabel_, 1);

    btnSelFocus_ = new QPushButton(QStringLiteral("设为 Ego 中心"), selectionCard);
    btnSelFocus_->setEnabled(false);
    connect(btnSelFocus_, &QPushButton::clicked, this, [this]() {
        if (!selectedStudentId_.isEmpty()) {
            graphCanvas_->focusStudent(selectedStudentId_, true);
        }
    });
    selLayout->addWidget(btnSelFocus_, 0);

    btnSelNeighbors_ = new QPushButton(QStringLiteral("高亮 1/2 度好友"), selectionCard);
    btnSelNeighbors_->setEnabled(false);
    connect(btnSelNeighbors_, &QPushButton::clicked, this, [this]() {
        if (!selectedStudentId_.isEmpty()) {
            onHighlightStudentNeighborhood(selectedStudentId_);
        }
    });
    selLayout->addWidget(btnSelNeighbors_, 0);

    btnSelRecommend_ = new QPushButton(QStringLiteral("查好友推荐"), selectionCard);
    btnSelRecommend_->setEnabled(false);
    connect(btnSelRecommend_, &QPushButton::clicked, this, [this]() {
        if (!selectedStudentId_.isEmpty() && recommendPanel_) {
            rightTabs_->setCurrentWidget(recommendPanel_);
            recommendPanel_->recommendForStudent(selectedStudentId_);
        }
    });
    selLayout->addWidget(btnSelRecommend_, 0);

    leftLayout->addWidget(selectionCard, 0);

    // 右侧：按三人职责划分的三大功能面板
    rightTabs_ = new QTabWidget(splitter);
    rightTabs_->setObjectName(QStringLiteral("featureTabs"));
    rightTabs_->setMinimumWidth(440);

    dataPanel_ = new DataPanel(this);
    connect(dataPanel_, &DataPanel::studentSelected, this, [this](const QString &id) {
        selectedStudentId_ = id;
        graphCanvas_->selectStudent(id, true);
        updateSelectionCard();
    });
    connect(dataPanel_, &DataPanel::studentFocusRequested, this, [this](const QString &id) {
        graphCanvas_->focusStudent(id, true);
    });
    connect(dataPanel_, &DataPanel::dataMutated, this, &MainWindow::refreshAllViews);
    connect(dataPanel_, &DataPanel::statusMessage, this, [this](const QString &msg) {
        statusBar()->showMessage(msg, 5000);
    });
    rightTabs_->addTab(dataPanel_, QStringLiteral("数据管理"));
    analysisPanel_ = new AnalysisPanel(this);
    connect(analysisPanel_, &AnalysisPanel::studentFocusRequested, this, [this](const QString &id) {
        graphCanvas_->focusStudent(id, true);
    });
    connect(analysisPanel_, &AnalysisPanel::statusMessage, this, [this](const QString &msg) {
        statusBar()->showMessage(msg, 5000);
    });
    rightTabs_->addTab(analysisPanel_, QStringLiteral("图分析"));
    recommendPanel_ = new RecommendPanel(this);
    connect(recommendPanel_, &RecommendPanel::studentFocusRequested, this, [this](const QString &id) {
        graphCanvas_->focusStudent(id, true);
    });
    connect(recommendPanel_, &RecommendPanel::dataMutated, this, &MainWindow::refreshAllViews);
    connect(recommendPanel_, &RecommendPanel::statusMessage, this, [this](const QString &msg) {
        statusBar()->showMessage(msg, 5000);
    });
    rightTabs_->addTab(recommendPanel_, QStringLiteral("推荐与性能"));

    splitter->addWidget(leftContainer);
    splitter->addWidget(rightTabs_);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    splitter->setSizes({860, 520});

    rootLayout->addWidget(splitter, 1);
    setCentralWidget(central);
}

void MainWindow::setupStatusBar() {
    statsStatusLabel_ = new QLabel(QStringLiteral("学生：0 | 好友边：0"), this);
    modeStatusLabel_ = new QLabel(QStringLiteral("视图模式：全图总览"), this);

    statusBar()->addPermanentWidget(modeStatusLabel_);
    statusBar()->addPermanentWidget(statsStatusLabel_);
    statusBar()->showMessage(QStringLiteral("就绪"));
}

bool MainWindow::loadPresetDataset(const QString &tag) {
    const QDir dir(dataDirectory());
    const QString stuPath = dir.filePath(QStringLiteral("students_%1.csv").arg(tag));
    const QString edgePath = dir.filePath(QStringLiteral("edges_%1.csv").arg(tag));

    if (!QFileInfo::exists(stuPath) || !QFileInfo::exists(edgePath)) {
        QMessageBox::warning(
            this,
            QStringLiteral("未找到数据集文件"),
            QStringLiteral("在目录 %1 中未找到：\n%2\n%3")
                .arg(dir.absolutePath(), stuPath, edgePath)
        );
        return false;
    }

    QString label = tag;
    if (tag == QStringLiteral("tiny")) {
        label = QStringLiteral("Tiny 冒烟集");
    } else if (tag == QStringLiteral("500")) {
        label = QStringLiteral("500人标准集");
    } else if (tag == QStringLiteral("5000")) {
        label = QStringLiteral("5000人规模集");
    }

    return importCsvFiles(stuPath, edgePath, label);
}

bool MainWindow::importCsvFiles(
    const QString &studentsPath,
    const QString &edgesPath,
    const QString &label
) {
    if (!engine_) {
        return false;
    }

    QApplication::setOverrideCursor(Qt::WaitCursor);
    SocialImportReport report{};
    const QByteArray stuBytes = studentsPath.toUtf8();
    const QByteArray edgeBytes = edgesPath.toUtf8();
    const SocialStatus st = social_import_csv(
        engine_.get(), stuBytes.constData(), edgeBytes.constData(), &report
    );
    QApplication::restoreOverrideCursor();

    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("CSV 导入失败"),
            QStringLiteral("无法导入所选文件（错误码：%1）。\n学生表：%2\n边表：%3")
                .arg(social_gui::statusText(st), studentsPath, edgesPath)
        );
        return false;
    }

    currentDatasetLabel_ = label;
    selectedStudentId_.clear();
    graphCanvas_->clearHighlights();
    graphCanvas_->clearCommunityColoring();
    if (recommendPanel_) {
        recommendPanel_->onDatasetReset();
    }
    graphCanvas_->setViewMode(GraphCanvas::ViewMode::Auto);

    refreshAllViews(
        QStringLiteral("已导入 %1（学生 %2，无向边 %3）")
            .arg(label)
            .arg(report.students_loaded)
            .arg(report.edges_loaded)
    );

    if (report.students_skipped > 0 || report.edges_skipped_self_loop > 0 ||
        report.edges_skipped_duplicate > 0 || report.edges_skipped_dangling > 0) {
        QMessageBox::information(
            this, QStringLiteral("CSV 导入报告"), formatImportReport(label, report)
        );
    }
    return true;
}

bool MainWindow::exportCsvFiles(const QString &studentsPath, const QString &edgesPath) {
    if (!engine_) {
        return false;
    }

    const QByteArray stuBytes = studentsPath.toUtf8();
    const QByteArray edgeBytes = edgesPath.toUtf8();
    const SocialStatus st = social_export_csv(
        engine_.get(), stuBytes.constData(), edgeBytes.constData()
    );
    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("CSV 导出失败"),
            QStringLiteral("导出失败（错误码：%1）。").arg(social_gui::statusText(st))
        );
        return false;
    }

    statusBar()->showMessage(
        QStringLiteral("已导出 CSV：%1 / %2").arg(studentsPath, edgesPath), 5000
    );
    return true;
}

void MainWindow::onQuickLoadTiny() {
    loadPresetDataset(QStringLiteral("tiny"));
}

void MainWindow::onQuickLoad500() {
    loadPresetDataset(QStringLiteral("500"));
}

void MainWindow::onQuickLoad5000() {
    loadPresetDataset(QStringLiteral("5000"));
}

void MainWindow::onImportCsvDialog() {
    const QString initDir = dataDirectory();
    const QString stuPath = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("选择学生信息表 (students_*.csv)"),
        initDir,
        QStringLiteral("CSV 文件 (*.csv);;所有文件 (*.*)")
    );
    if (stuPath.isEmpty()) {
        return;
    }

    const QString edgePath = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("选择好友关系表 (edges_*.csv)"),
        QFileInfo(stuPath).absolutePath(),
        QStringLiteral("CSV 文件 (*.csv);;所有文件 (*.*)")
    );
    if (edgePath.isEmpty()) {
        return;
    }

    const QString label = QFileInfo(stuPath).fileName();
    importCsvFiles(stuPath, edgePath, label);
}

void MainWindow::onExportCsvDialog() {
    const QString dir = QFileDialog::getExistingDirectory(
        this, QStringLiteral("选择导出目录"), dataDirectory()
    );
    if (dir.isEmpty()) {
        return;
    }

    const QString stuPath = QDir(dir).filePath(QStringLiteral("students_export.csv"));
    const QString edgePath = QDir(dir).filePath(QStringLiteral("edges_export.csv"));
    if (exportCsvFiles(stuPath, edgePath)) {
        QMessageBox::information(
            this,
            QStringLiteral("导出成功"),
            QStringLiteral("已成功导出当前图数据到：\n• %1\n• %2").arg(stuPath, edgePath)
        );
    }
}

void MainWindow::onClearEngine() {
    if (!engine_) {
        return;
    }
    const auto reply = QMessageBox::question(
        this,
        QStringLiteral("确认清空"),
        QStringLiteral("确定清空当前内存中的所有学生与好友关系吗？")
    );
    if (reply != QMessageBox::Yes) {
        return;
    }

    social_engine_clear(engine_.get());
    currentDatasetLabel_ = QStringLiteral("空数据集");
    selectedStudentId_.clear();
    graphCanvas_->clearHighlights();
    graphCanvas_->clearCommunityColoring();
    if (recommendPanel_) {
        recommendPanel_->onDatasetReset();
    }
    refreshAllViews(QStringLiteral("已清空所有数据"));
}

void MainWindow::onShowAboutDialog() {
    QMessageBox::about(
        this,
        QStringLiteral("关于校园社交网络分析与好友推荐系统"),
        QStringLiteral(
            "<h3>校园社交网络分析与好友推荐系统</h3>"
            "<p>采用<b>纯 C11 自研核心 + 严格 C API 契约 + Qt 6 表现层</b>四层解耦架构：</p>"
            "<ul>"
            "<li><b>L1 数据结构层</b>：链地址哈希表、无向邻接表、循环队列、并查集、通用二叉堆</li>"
            "<li><b>L2 核心算法层</b>：CRUD/CSV、BFS 最短链、连通分量、小根堆 Top-K 推荐、PageRank 排行、消息传播与 LPA 社群</li>"
            "<li><b>L3 校验与基准</b>：命令行工具、自动化对拍、500 vs 5000 性能基准</li>"
            "<li><b>L4 图形界面层</b>：仅通过 <code>include/social_api.h</code> 交互，零课内算法侵入</li>"
            "</ul>"
        )
    );
}

void MainWindow::onStudentSelected(const QString &studentId) {
    selectedStudentId_ = studentId;
    if (dataPanel_) {
        dataPanel_->setSelectedStudentId(studentId);
    }
    if (analysisPanel_) {
        analysisPanel_->setSelectedStudentId(studentId);
    }
    if (recommendPanel_) {
        recommendPanel_->setSelectedStudentId(studentId);
    }
    updateSelectionCard();
}

void MainWindow::onHighlightStudentNeighborhood(const QString &studentId) {
    if (analysisPanel_) {
        rightTabs_->setCurrentWidget(analysisPanel_);
        analysisPanel_->queryNeighborhoodFor(studentId);
    }
}

void MainWindow::refreshAllViews(const QString &reason) {
    if (analysisPanel_) {
        analysisPanel_->onDatasetReset();
    }
    if (graphCanvas_) {
        graphCanvas_->reloadGraph(true);
    }
    if (dataPanel_) {
        dataPanel_->refresh();
    }
    if (recommendPanel_) {
        recommendPanel_->refreshLeaderboard();
    }
    updateStatsSummary();
    updateSelectionCard();
    if (!reason.isEmpty()) {
        statusBar()->showMessage(reason, 5000);
    }
}

void MainWindow::updateStatsSummary() {
    size_t studentCount = 0;
    size_t edgeCount = 0;
    if (engine_) {
        social_engine_stats(engine_.get(), &studentCount, &edgeCount);
    }

    if (datasetBadgeLabel_) {
        datasetBadgeLabel_->setText(
            QStringLiteral(" %1  |  %2 人 · %3 边 ")
                .arg(currentDatasetLabel_)
                .arg(studentCount)
                .arg(edgeCount)
        );
    }
    if (statsStatusLabel_) {
        statsStatusLabel_->setText(
            QStringLiteral("学生：%1  |  好友边：%2").arg(studentCount).arg(edgeCount)
        );
    }
    if (modeStatusLabel_ && graphCanvas_) {
        modeStatusLabel_->setText(graphCanvas_->currentModeSummary());
    }
}

void MainWindow::updateSelectionCard() {
    if (!engine_ || selectedStudentId_.isEmpty()) {
        selectionCardLabel_->setText(
            QStringLiteral("未选中学生节点。提示：点击画布节点查看详情，双击可设为 Ego 焦点中心。")
        );
        btnSelFocus_->setEnabled(false);
        btnSelNeighbors_->setEnabled(false);
        btnSelRecommend_->setEnabled(false);
        return;
    }

    SocialStudent stu{};
    const QByteArray bytes = selectedStudentId_.toUtf8();
    if (social_get_student(engine_.get(), bytes.constData(), &stu) != SOCIAL_OK) {
        selectedStudentId_.clear();
        selectionCardLabel_->setText(QStringLiteral("所选节点已不存在。"));
        btnSelFocus_->setEnabled(false);
        btnSelNeighbors_->setEnabled(false);
        btnSelRecommend_->setEnabled(false);
        return;
    }

    selectionCardLabel_->setText(
        QStringLiteral("<b>%1</b>（%2） · %3 · %4 级 · 性别：%5 · 当前好友数：<b>%6</b>")
            .arg(social_gui::fromUtf8(stu.name))
            .arg(social_gui::fromUtf8(stu.id))
            .arg(social_gui::fromUtf8(stu.major))
            .arg(stu.grade)
            .arg(social_gui::fromUtf8(stu.gender))
            .arg(stu.degree)
    );
    btnSelFocus_->setEnabled(true);
    btnSelNeighbors_->setEnabled(true);
    btnSelRecommend_->setEnabled(true);
}
