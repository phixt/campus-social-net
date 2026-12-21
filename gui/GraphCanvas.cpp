#include "GraphCanvas.h"

#include <QAction>
#include <QBrush>
#include <QComboBox>
#include <QFont>
#include <QFontMetricsF>
#include <QFrame>
#include <QGraphicsEllipseItem>
#include <QGraphicsItem>
#include <QGraphicsLineItem>
#include <QGraphicsScene>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPen>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {

constexpr size_t kAutoEgoThreshold = 600;
constexpr double kPi = 3.14159265358979323846;

QString canonicalEdgeKey(const QString &a, const QString &b) {
    return (a < b) ? (a + QLatin1Char('|') + b) : (b + QLatin1Char('|') + a);
}

QColor waveColorForDepth(int depth) {
    static const QColor kWavePalette[] = {
        QColor(QStringLiteral("#EF4444")),
        QColor(QStringLiteral("#F97316")),
        QColor(QStringLiteral("#EAB308")),
        QColor(QStringLiteral("#06B6D4")),
        QColor(QStringLiteral("#3B82F6")),
        QColor(QStringLiteral("#8B5CF6"))
    };
    const int idx = (depth < 0) ? 0 : (depth % 6);
    return kWavePalette[idx];
}

} // namespace

class GraphCanvas::CanvasView : public QGraphicsView {
public:
    explicit CanvasView(QGraphicsScene *scene, GraphCanvas *owner)
        : QGraphicsView(scene, owner), owner_(owner) {
        setRenderHints(
            QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform
        );
        setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
        setDragMode(QGraphicsView::ScrollHandDrag);
        setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        setResizeAnchor(QGraphicsView::AnchorViewCenter);
        setBackgroundBrush(QColor(QStringLiteral("#FAFBFD")));
        setFrameShape(QFrame::NoFrame);
    }

    double currentZoom() const { return transform().m11(); }

    void zoomBy(double factor) {
        const double cur = currentZoom();
        const double clamped = std::clamp(cur * factor, 0.12, 6.0);
        const double actualFactor = clamped / std::max(1e-6, cur);
        if (std::fabs(actualFactor - 1.0) < 1e-4) {
            return;
        }
        scale(actualFactor, actualFactor);
        if (owner_) {
            owner_->updateZoomIndicator();
            owner_->updateLabelVisibility();
        }
    }

protected:
    void wheelEvent(QWheelEvent *event) override {
        const double delta = static_cast<double>(event->angleDelta().y());
        if (std::fabs(delta) < 1e-3) {
            event->ignore();
            return;
        }
        // 细腻统一的滚轮步进（兼容高精度触控板与普通鼠标滚轮）
        const double steps = delta / 120.0;
        const double factor = std::pow(1.12, steps);
        zoomBy(factor);
        event->accept();
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && !itemAt(event->pos()) && owner_) {
            owner_->onFitViewClicked();
            event->accept();
            return;
        }
        QGraphicsView::mouseDoubleClickEvent(event);
    }

private:
    GraphCanvas *owner_ = nullptr;
};

/*
 * 屏幕恒定像素尺寸标签（ItemIgnoresTransformations）：
 * 无论画布放大或缩小，字体始终保持清晰锐利、不被边线穿过。
 */
class GraphCanvas::LabelItem : public QGraphicsItem {
public:
    LabelItem(QString text, double nodeRadius)
        : text_(std::move(text)), nodeRadius_(nodeRadius) {
        setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
        setAcceptedMouseButtons(Qt::NoButton);
        setZValue(25.0);
        updateGeometry();
    }

    void setEmphasized(bool emphasized) {
        if (emphasized_ == emphasized) {
            return;
        }
        emphasized_ = emphasized;
        prepareGeometryChange();
        updateGeometry();
        update();
    }

    QRectF boundingRect() const override { return pillRect_.adjusted(-1.0, -1.0, 1.0, 1.0); }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override {
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setRenderHint(QPainter::TextAntialiasing, true);

        const QColor bg = emphasized_ ? QColor(239, 246, 255, 238) : QColor(255, 255, 255, 212);
        const QColor border = emphasized_ ? QColor(37, 99, 235, 190) : QColor(203, 213, 225, 175);
        const QColor fg = emphasized_ ? QColor(QStringLiteral("#1E3A8A")) : QColor(QStringLiteral("#1E293B"));

        painter->setBrush(bg);
        painter->setPen(QPen(border, emphasized_ ? 1.1 : 0.8));
        painter->drawRoundedRect(pillRect_, 4.0, 4.0);

        painter->setFont(font_);
        painter->setPen(fg);
        painter->drawText(pillRect_, Qt::AlignCenter, text_);
    }

private:
    void updateGeometry() {
        font_ = QFont(QStringLiteral("Microsoft YaHei UI"), emphasized_ ? 9 : 8);
        font_.setBold(emphasized_);
        font_.setStyleStrategy(QFont::PreferAntialias);

        const QFontMetricsF fm(font_);
        const double textW = fm.horizontalAdvance(text_);
        const double textH = fm.height();
        const double padX = 5.0;
        const double padY = 2.0;
        const double w = textW + padX * 2.0;
        const double h = textH + padY * 2.0;
        const double topY = std::max(10.0, nodeRadius_ * 0.72) + 4.0;
        pillRect_ = QRectF(-w / 2.0, topY, w, h);
    }

    QString text_;
    double nodeRadius_ = 10.0;
    bool emphasized_ = false;
    QFont font_;
    QRectF pillRect_;
};

class GraphCanvas::NodeItem : public QGraphicsEllipseItem {
public:
    NodeItem(QString studentId, double radius, GraphCanvas *owner)
        : QGraphicsEllipseItem(-radius, -radius, radius * 2.0, radius * 2.0),
          studentId_(std::move(studentId)),
          owner_(owner) {
        setAcceptHoverEvents(true);
        setCursor(Qt::PointingHandCursor);
        setZValue(10.0);
    }

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && owner_) {
            owner_->handleNodeClicked(studentId_);
            event->accept();
            return;
        }
        QGraphicsEllipseItem::mousePressEvent(event);
    }

    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override {
        if (event->button() == Qt::LeftButton && owner_) {
            owner_->handleNodeDoubleClicked(studentId_);
            event->accept();
            return;
        }
        QGraphicsEllipseItem::mouseDoubleClickEvent(event);
    }

    void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override {
        if (owner_) {
            owner_->showNodeContextMenu(studentId_, event->screenPos());
            event->accept();
            return;
        }
        QGraphicsEllipseItem::contextMenuEvent(event);
    }

private:
    QString studentId_;
    GraphCanvas *owner_ = nullptr;
};

GraphCanvas::GraphCanvas(QWidget *parent) : QWidget(parent) {
    setupUi();
}

void GraphCanvas::setupUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(6);

    // 顶部画布控制条
    auto *barFrame = new QFrame(this);
    barFrame->setObjectName(QStringLiteral("panelCard"));
    auto *barLayout = new QHBoxLayout(barFrame);
    barLayout->setContentsMargins(10, 6, 10, 6);
    barLayout->setSpacing(6);

    auto *modeLbl = new QLabel(QStringLiteral("视图："), barFrame);
    barLayout->addWidget(modeLbl);

    modeCombo_ = new QComboBox(barFrame);
    modeCombo_->setMinimumWidth(134);
    modeCombo_->addItem(QStringLiteral("自动（推荐）"), static_cast<int>(ViewMode::Auto));
    modeCombo_->addItem(QStringLiteral("全图总览"), static_cast<int>(ViewMode::FullGraph));
    modeCombo_->addItem(QStringLiteral("Ego 焦点子图"), static_cast<int>(ViewMode::EgoNetwork));
    connect(modeCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &GraphCanvas::onModeComboChanged);
    barLayout->addWidget(modeCombo_);

    auto *hopLbl = new QLabel(QStringLiteral("Ego 跳数："), barFrame);
    barLayout->addWidget(hopLbl);

    hopsSpin_ = new QSpinBox(barFrame);
    hopsSpin_->setRange(1, 2);
    hopsSpin_->setValue(egoHops_);
    hopsSpin_->setFixedWidth(58);
    connect(hopsSpin_, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &GraphCanvas::onHopsChanged);
    barLayout->addWidget(hopsSpin_);

    btnFocusSelected_ = new QPushButton(QStringLiteral("聚焦选中"), barFrame);
    connect(btnFocusSelected_, &QPushButton::clicked, this, &GraphCanvas::onFocusSelectedClicked);
    barLayout->addWidget(btnFocusSelected_);

    btnToggleLabels_ = new QPushButton(QStringLiteral("标签:开"), barFrame);
    connect(btnToggleLabels_, &QPushButton::clicked, this, &GraphCanvas::onToggleLabelsClicked);
    barLayout->addWidget(btnToggleLabels_);

    auto *btnReset = new QPushButton(QStringLiteral("清除高亮"), barFrame);
    connect(btnReset, &QPushButton::clicked, this, &GraphCanvas::onResetHighlightClicked);
    barLayout->addWidget(btnReset);

    barLayout->addStretch(1);

    auto *btnZoomOut = new QPushButton(QStringLiteral("−"), barFrame);
    btnZoomOut->setProperty("compact", true);
    btnZoomOut->setToolTip(QStringLiteral("缩小画布"));
    connect(btnZoomOut, &QPushButton::clicked, this, &GraphCanvas::onZoomOutClicked);
    barLayout->addWidget(btnZoomOut);

    zoomLabel_ = new QLabel(QStringLiteral("100%"), barFrame);
    zoomLabel_->setObjectName(QStringLiteral("zoomBadge"));
    zoomLabel_->setAlignment(Qt::AlignCenter);
    barLayout->addWidget(zoomLabel_);

    auto *btnZoomIn = new QPushButton(QStringLiteral("+"), barFrame);
    btnZoomIn->setProperty("compact", true);
    btnZoomIn->setToolTip(QStringLiteral("放大画布"));
    connect(btnZoomIn, &QPushButton::clicked, this, &GraphCanvas::onZoomInClicked);
    barLayout->addWidget(btnZoomIn);

    auto *btnFit = new QPushButton(QStringLiteral("适应窗口"), barFrame);
    btnFit->setToolTip(QStringLiteral("重置视野以完整显示当前图（双击画布空白处也可触发）"));
    connect(btnFit, &QPushButton::clicked, this, &GraphCanvas::onFitViewClicked);
    barLayout->addWidget(btnFit);

    root->addWidget(barFrame, 0);

    // 主画布卡片
    auto *canvasCard = new QFrame(this);
    canvasCard->setObjectName(QStringLiteral("panelCard"));
    auto *cardLayout = new QVBoxLayout(canvasCard);
    cardLayout->setContentsMargins(6, 6, 6, 6);
    cardLayout->setSpacing(4);

    auto *infoRow = new QHBoxLayout();
    infoRow->setContentsMargins(4, 0, 4, 0);
    bannerLabel_ = new QLabel(QStringLiteral("画布就绪：等待加载数据集"), canvasCard);
    bannerLabel_->setObjectName(QStringLiteral("mutedText"));
    infoRow->addWidget(bannerLabel_, 1);

    centerHintLabel_ = new QLabel(QString(), canvasCard);
    centerHintLabel_->setObjectName(QStringLiteral("mutedText"));
    infoRow->addWidget(centerHintLabel_, 0);
    cardLayout->addLayout(infoRow, 0);

    scene_ = new QGraphicsScene(this);
    view_ = new CanvasView(scene_, this);
    cardLayout->addWidget(view_, 1);

    legendLabel_ = new QLabel(canvasCard);
    legendLabel_->setObjectName(QStringLiteral("mutedText"));
    legendLabel_->setTextFormat(Qt::RichText);
    legendLabel_->setWordWrap(true);
    cardLayout->addWidget(legendLabel_, 0);

    root->addWidget(canvasCard, 1);
    updateLegendAndBanner();
}

void GraphCanvas::setEngine(SocialEngine *engine) {
    engine_ = engine;
}

GraphCanvas::ViewMode GraphCanvas::effectiveViewMode() const {
    if (!engine_) {
        return ViewMode::FullGraph;
    }
    if (requestedMode_ != ViewMode::Auto) {
        return requestedMode_;
    }
    size_t stuCnt = 0;
    size_t edgeCnt = 0;
    social_engine_stats(engine_, &stuCnt, &edgeCnt);
    return (stuCnt > kAutoEgoThreshold) ? ViewMode::EgoNetwork : ViewMode::FullGraph;
}

QString GraphCanvas::currentModeSummary() const {
    if (activeMode_ == ViewMode::EgoNetwork) {
        return QStringLiteral("Ego 焦点子图（中心 %1，%2 跳，展示 %3 点 / %4 边）")
            .arg(egoCenterId_.isEmpty() ? QStringLiteral("-") : egoCenterId_)
            .arg(egoHops_)
            .arg(nodes_.size())
            .arg(edges_.size());
    }
    return QStringLiteral("全图总览（展示 %1 点 / %2 边）")
        .arg(nodes_.size())
        .arg(edges_.size());
}

QString GraphCanvas::pickDefaultCenterId() const {
    if (!engine_) {
        return QString();
    }
    // 调用纯 C 排行榜接口获取度数最高节点作为大规模图的默认焦点中心
    social_gui::RankListGuard top1;
    if (social_get_leaderboard(engine_, SOCIAL_RANK_BY_DEGREE, 1, top1.ptr()) == SOCIAL_OK &&
        top1->count > 0) {
        return social_gui::fromUtf8(top1->items[0].student.id);
    }
    social_gui::StudentListGuard first;
    if (social_list_students(engine_, 0, 1, first.ptr()) == SOCIAL_OK && first->count > 0) {
        return social_gui::fromUtf8(first->items[0].id);
    }
    return QString();
}

void GraphCanvas::reloadGraph(bool autoPickCenterIfNeeded) {
    scene_->clear();
    nodes_.clear();
    edges_.clear();
    idToRenderIdx_.clear();

    if (!engine_) {
        updateLegendAndBanner();
        return;
    }

    size_t totalStu = 0;
    size_t totalEdges = 0;
    social_engine_stats(engine_, &totalStu, &totalEdges);
    if (totalStu == 0) {
        egoCenterId_.clear();
        selectedId_.clear();
        extraPinnedIds_.clear();
        updateLegendAndBanner();
        emit viewSummaryChanged(currentModeSummary());
        return;
    }

    activeMode_ = effectiveViewMode();

    // 检查当前中心是否仍有效
    if (!egoCenterId_.isEmpty()) {
        SocialStudent check{};
        const QByteArray bytes = egoCenterId_.toUtf8();
        if (social_get_student(engine_, bytes.constData(), &check) != SOCIAL_OK) {
            egoCenterId_.clear();
        }
    }
    if (!selectedId_.isEmpty()) {
        SocialStudent check{};
        const QByteArray bytes = selectedId_.toUtf8();
        if (social_get_student(engine_, bytes.constData(), &check) != SOCIAL_OK) {
            selectedId_.clear();
        }
    }

    if (activeMode_ == ViewMode::EgoNetwork) {
        if (egoCenterId_.isEmpty() && autoPickCenterIfNeeded) {
            egoCenterId_ = !selectedId_.isEmpty() ? selectedId_ : pickDefaultCenterId();
        }
        loadEgoGraphData(egoCenterId_, egoHops_, extraPinnedIds_);
        computeEgoConcentricLayout();
    } else {
        extraPinnedIds_.clear();
        loadFullGraphData();
        computeFullGraphLayout();
    }

    rebuildSceneItems();
    refreshItemStyles();
    onFitViewClicked();
    updateLegendAndBanner();
    emit viewSummaryChanged(currentModeSummary());
}

void GraphCanvas::loadFullGraphData() {
    social_gui::StudentListGuard stuList;
    social_gui::EdgeListGuard edgeList;

    if (social_list_students(engine_, 0, 0, stuList.ptr()) != SOCIAL_OK) {
        return;
    }
    if (social_list_edges(engine_, edgeList.ptr()) != SOCIAL_OK) {
        return;
    }

    nodes_.reserve(static_cast<int>(stuList->count));
    for (size_t i = 0; i < stuList->count; ++i) {
        RenderNode rn;
        rn.student = stuList->items[i];
        rn.hop = -1;
        idToRenderIdx_[std::string(rn.student.id)] = nodes_.size();
        nodes_.push_back(rn);
    }

    edges_.reserve(static_cast<int>(edgeList->count));
    for (size_t i = 0; i < edgeList->count; ++i) {
        const auto itU = idToRenderIdx_.find(std::string(edgeList->items[i].u_id));
        const auto itV = idToRenderIdx_.find(std::string(edgeList->items[i].v_id));
        if (itU != idToRenderIdx_.end() && itV != idToRenderIdx_.end()) {
            RenderEdge re;
            re.uIdx = itU->second;
            re.vIdx = itV->second;
            edges_.push_back(re);
        }
    }
}

void GraphCanvas::loadEgoGraphData(
    const QString &centerId,
    int hops,
    const QVector<QString> &extraIds
) {
    if (centerId.isEmpty()) {
        return;
    }

    const QByteArray centerBytes = centerId.toUtf8();
    social_gui::StudentListGuard egoNodes;
    social_gui::EdgeListGuard egoEdges;
    if (social_get_ego_graph(engine_, centerBytes.constData(), hops, egoNodes.ptr(), egoEdges.ptr()) !=
        SOCIAL_OK) {
        return;
    }

    // 通过纯 C 接口获取 1 度好友，用于同心圆层级标定（不做任何图遍历）
    social_gui::StudentListGuard hop1List;
    std::unordered_map<std::string, bool> hop1Lookup;
    if (social_get_friends(engine_, centerBytes.constData(), hop1List.ptr()) == SOCIAL_OK) {
        for (size_t i = 0; i < hop1List->count; ++i) {
            hop1Lookup[std::string(hop1List->items[i].id)] = true;
        }
    }

    const std::string centerKey = centerBytes.toStdString();
    nodes_.reserve(static_cast<int>(egoNodes->count) + extraIds.size());
    for (size_t i = 0; i < egoNodes->count; ++i) {
        RenderNode rn;
        rn.student = egoNodes->items[i];
        const std::string key(rn.student.id);
        if (key == centerKey) {
            rn.hop = 0;
        } else if (hop1Lookup.find(key) != hop1Lookup.end()) {
            rn.hop = 1;
        } else {
            rn.hop = 2;
        }
        idToRenderIdx_[key] = nodes_.size();
        nodes_.push_back(rn);
    }

    // 若存在路径/传播补充节点（在大规模 Ego 视图中保证路径链完整可见），逐个向 C 引擎查询补充
    for (const QString &extraId : extraIds) {
        const QByteArray b = extraId.toUtf8();
        const std::string key = b.toStdString();
        if (idToRenderIdx_.find(key) != idToRenderIdx_.end()) {
            continue;
        }
        SocialStudent stu{};
        if (social_get_student(engine_, b.constData(), &stu) == SOCIAL_OK) {
            RenderNode rn;
            rn.student = stu;
            rn.hop = 3;
            idToRenderIdx_[key] = nodes_.size();
            nodes_.push_back(rn);
        }
    }

    edges_.reserve(static_cast<int>(egoEdges->count));
    QSet<QString> addedEdgeKeys;
    for (size_t i = 0; i < egoEdges->count; ++i) {
        const auto itU = idToRenderIdx_.find(std::string(egoEdges->items[i].u_id));
        const auto itV = idToRenderIdx_.find(std::string(egoEdges->items[i].v_id));
        if (itU != idToRenderIdx_.end() && itV != idToRenderIdx_.end()) {
            RenderEdge re;
            re.uIdx = itU->second;
            re.vIdx = itV->second;
            edges_.push_back(re);
            addedEdgeKeys.insert(canonicalEdgeKey(
                social_gui::fromUtf8(egoEdges->items[i].u_id),
                social_gui::fromUtf8(egoEdges->items[i].v_id)
            ));
        }
    }

    // 补充路径相邻点之间的已知无向边（通过 social_has_friendship 确认）
    for (int i = 0; i + 1 < extraIds.size(); ++i) {
        const QString &a = extraIds[i];
        const QString &b = extraIds[i + 1];
        const QString eKey = canonicalEdgeKey(a, b);
        if (addedEdgeKeys.contains(eKey)) {
            continue;
        }
        int connected = 0;
        const QByteArray ba = a.toUtf8();
        const QByteArray bb = b.toUtf8();
        if (social_has_friendship(engine_, ba.constData(), bb.constData(), &connected) == SOCIAL_OK &&
            connected) {
            const auto itU = idToRenderIdx_.find(ba.toStdString());
            const auto itV = idToRenderIdx_.find(bb.toStdString());
            if (itU != idToRenderIdx_.end() && itV != idToRenderIdx_.end()) {
                RenderEdge re;
                re.uIdx = itU->second;
                re.vIdx = itV->second;
                edges_.push_back(re);
                addedEdgeKeys.insert(eKey);
            }
        }
    }
}

void GraphCanvas::computeFullGraphLayout() {
    if (nodes_.isEmpty()) {
        return;
    }
    if (nodes_.size() <= 45) {
        computeSmallForceLayout();
    } else {
        computeClusteredLayout();
    }
}

void GraphCanvas::computeSmallForceLayout() {
    const int n = nodes_.size();
    const double initR = 140.0 + n * 5.5;
    for (int i = 0; i < n; ++i) {
        const double angle = (2.0 * kPi * i) / static_cast<double>(n);
        nodes_[i].pos = QPointF(initR * std::cos(angle), initR * std::sin(angle));
    }

    // 仅用于 2D 画布排版的轻量力导向松弛（纯几何美学）
    const double area = 700.0 * 520.0;
    const double k = std::sqrt(area / static_cast<double>(n));
    double temp = 95.0;
    QVector<QPointF> disp(n, QPointF(0.0, 0.0));

    for (int iter = 0; iter < 110; ++iter) {
        for (int i = 0; i < n; ++i) {
            disp[i] = QPointF(0.0, 0.0);
        }

        // 节点间斥力
        for (int i = 0; i < n; ++i) {
            for (int j = i + 1; j < n; ++j) {
                const double dx = nodes_[i].pos.x() - nodes_[j].pos.x();
                const double dy = nodes_[i].pos.y() - nodes_[j].pos.y();
                const double dist = std::max(1.0, std::hypot(dx, dy));
                const double force = (k * k) / dist;
                const double fx = (dx / dist) * force;
                const double fy = (dy / dist) * force;
                disp[i].rx() += fx;
                disp[i].ry() += fy;
                disp[j].rx() -= fx;
                disp[j].ry() -= fy;
            }
        }

        // 边引力
        for (const RenderEdge &e : edges_) {
            const double dx = nodes_[e.uIdx].pos.x() - nodes_[e.vIdx].pos.x();
            const double dy = nodes_[e.uIdx].pos.y() - nodes_[e.vIdx].pos.y();
            const double dist = std::max(1.0, std::hypot(dx, dy));
            const double force = (dist * dist) / k;
            const double fx = (dx / dist) * force;
            const double fy = (dy / dist) * force;
            disp[e.uIdx].rx() -= fx;
            disp[e.uIdx].ry() -= fy;
            disp[e.vIdx].rx() += fx;
            disp[e.vIdx].ry() += fy;
        }

        // 轻微向心力防止孤立点飘太远
        for (int i = 0; i < n; ++i) {
            const double pull = (nodes_[i].student.degree == 0) ? 0.06 : 0.025;
            disp[i].rx() -= nodes_[i].pos.x() * pull;
            disp[i].ry() -= nodes_[i].pos.y() * pull;

            const double d = std::hypot(disp[i].x(), disp[i].y());
            if (d > 1e-4) {
                const double step = std::min(d, temp);
                nodes_[i].pos.rx() += (disp[i].x() / d) * step;
                nodes_[i].pos.ry() += (disp[i].y() / d) * step;
            }
        }
        temp *= 0.96;
    }
}

void GraphCanvas::computeClusteredLayout() {
    // 按专业字段分组进行环形向日葵排布，保证 500 人规模毫秒级布局且视觉层次清晰
    std::unordered_map<std::string, QVector<int>> majorGroups;
    QVector<std::string> groupOrder;
    QVector<int> isolatedIndices;

    for (int i = 0; i < nodes_.size(); ++i) {
        if (nodes_[i].student.degree == 0) {
            isolatedIndices.push_back(i);
            continue;
        }
        const std::string key(nodes_[i].student.major);
        if (majorGroups.find(key) == majorGroups.end()) {
            groupOrder.push_back(key);
        }
        majorGroups[key].push_back(i);
    }

    const int groupCount = std::max(1, static_cast<int>(groupOrder.size()));
    const double ringRadius = 360.0 + std::sqrt(static_cast<double>(nodes_.size())) * 22.0;

    for (int g = 0; g < groupOrder.size(); ++g) {
        const QVector<int> &members = majorGroups[groupOrder[g]];
        const double groupAngle = (2.0 * kPi * g) / static_cast<double>(groupCount);
        const QPointF clusterCenter(
            ringRadius * std::cos(groupAngle), ringRadius * std::sin(groupAngle)
        );

        const int m = members.size();
        const double goldenAngle = 2.399963229728653;
        for (int k = 0; k < m; ++k) {
            const double r = 24.0 * std::sqrt(static_cast<double>(k + 1));
            const double theta = k * goldenAngle;
            nodes_[members[k]].pos = QPointF(
                clusterCenter.x() + r * std::cos(theta),
                clusterCenter.y() + r * std::sin(theta)
            );
        }
    }

    // 孤立节点排布在外围顶部弧线，方便直观识别
    const double isoRadius = ringRadius + 190.0;
    const int isoCnt = isolatedIndices.size();
    for (int i = 0; i < isoCnt; ++i) {
        const double t = (isoCnt == 1) ? 0.0 : (-0.35 + 0.70 * i / static_cast<double>(isoCnt - 1));
        const double angle = -kPi / 2.0 + t;
        nodes_[isolatedIndices[i]].pos = QPointF(
            isoRadius * std::cos(angle), isoRadius * std::sin(angle)
        );
    }
}

void GraphCanvas::computeEgoConcentricLayout() {
    QVector<int> hop1;
    QVector<int> hop2;
    QVector<int> hopExtra;
    int centerIdx = -1;

    for (int i = 0; i < nodes_.size(); ++i) {
        if (nodes_[i].hop == 0) {
            centerIdx = i;
        } else if (nodes_[i].hop == 1) {
            hop1.push_back(i);
        } else if (nodes_[i].hop == 2) {
            hop2.push_back(i);
        } else {
            hopExtra.push_back(i);
        }
    }

    if (centerIdx >= 0) {
        nodes_[centerIdx].pos = QPointF(0.0, 0.0);
    }

    const double r1 = std::max(145.0, hop1.size() * 6.5);
    for (int i = 0; i < hop1.size(); ++i) {
        const double angle = (2.0 * kPi * i) / static_cast<double>(hop1.size());
        nodes_[hop1[i]].pos = QPointF(r1 * std::cos(angle), r1 * std::sin(angle));
    }

    // 2 度好友分布在双层外环（若数量很多则轻微错开半径，防止节点重叠）
    const double r2Base = std::max(r1 + 155.0, hop2.size() * 2.2 + 180.0);
    for (int i = 0; i < hop2.size(); ++i) {
        const double angle = (2.0 * kPi * i) / static_cast<double>(hop2.size());
        const double rOffset = (hop2.size() > 80) ? ((i % 3) * 34.0) : 0.0;
        const double r = r2Base + rOffset;
        nodes_[hop2[i]].pos = QPointF(r * std::cos(angle), r * std::sin(angle));
    }

    // 路径补充节点排布在右侧清晰弧段
    const double rExtra = r2Base + 135.0;
    for (int i = 0; i < hopExtra.size(); ++i) {
        const double angle = -0.5 + (0.28 * i);
        nodes_[hopExtra[i]].pos = QPointF(rExtra * std::cos(angle), rExtra * std::sin(angle));
    }
}

void GraphCanvas::rebuildSceneItems() {
    scene_->clear();
    maxVisibleDegree_ = 0;

    // Ego 模式下绘制同心圆辅助参考圈
    if (activeMode_ == ViewMode::EgoNetwork && !nodes_.isEmpty()) {
        double maxR1 = 0.0;
        double maxR2 = 0.0;
        for (const RenderNode &rn : nodes_) {
            const double d = std::hypot(rn.pos.x(), rn.pos.y());
            if (rn.hop == 1) {
                maxR1 = std::max(maxR1, d);
            } else if (rn.hop == 2) {
                maxR2 = std::max(maxR2, d);
            }
        }
        QPen ringPen(QColor(QStringLiteral("#CBD5E1")), 1.1, Qt::DashLine);
        ringPen.setCosmetic(true);
        if (maxR1 > 10.0) {
            auto *c1 = scene_->addEllipse(-maxR1, -maxR1, maxR1 * 2.0, maxR1 * 2.0, ringPen);
            c1->setZValue(-10.0);
        }
        if (maxR2 > 10.0) {
            auto *c2 = scene_->addEllipse(-maxR2, -maxR2, maxR2 * 2.0, maxR2 * 2.0, ringPen);
            c2->setZValue(-10.0);
        }
    }

    // 边图元（使用 Cosmetic 细线保证任意缩放级别下视觉粗细均匀清晰）
    const bool denseGraph = edges_.size() > 350;
    QPen baseEdgePen(
        denseGraph ? QColor(148, 163, 184, 52) : QColor(148, 163, 184, 155),
        denseGraph ? 0.9 : 1.3
    );
    baseEdgePen.setCosmetic(true);

    for (RenderEdge &re : edges_) {
        const QPointF &p1 = nodes_[re.uIdx].pos;
        const QPointF &p2 = nodes_[re.vIdx].pos;
        auto *line = scene_->addLine(QLineF(p1, p2), baseEdgePen);
        line->setZValue(1.0);
        re.item = line;
    }

    // 节点与屏幕恒定字号标签图元
    for (RenderNode &rn : nodes_) {
        maxVisibleDegree_ = std::max(maxVisibleDegree_, rn.student.degree);
        const QString idStr = social_gui::fromUtf8(rn.student.id);
        const QString nameStr = social_gui::fromUtf8(rn.student.name);
        const QString majorStr = social_gui::fromUtf8(rn.student.major);
        const QString genderStr = social_gui::fromUtf8(rn.student.gender);
        const bool isCenter = (activeMode_ == ViewMode::EgoNetwork && idStr == egoCenterId_);
        const double radius = nodeRadiusForDegree(rn.student.degree, isCenter);

        auto *item = new NodeItem(idStr, radius, this);
        item->setPos(rn.pos);
        item->setToolTip(
            QStringLiteral("<b>%1</b> (%2)<br/>专业：%3<br/>年级：%4 | 性别：%5<br/>好友数：%6")
                .arg(nameStr, idStr, majorStr)
                .arg(rn.student.grade)
                .arg(genderStr)
                .arg(rn.student.degree)
        );
        scene_->addItem(item);
        rn.item = item;

        const QString labelText =
            (nodes_.size() <= 40) ? (idStr + QLatin1Char(' ') + nameStr) : nameStr;
        auto *lbl = new LabelItem(labelText, radius);
        lbl->setPos(rn.pos);
        scene_->addItem(lbl);
        rn.labelItem = lbl;
    }

    QRectF bounds = scene_->itemsBoundingRect();
    if (!bounds.isValid()) {
        bounds = QRectF(-200, -200, 400, 400);
    }
    scene_->setSceneRect(bounds.adjusted(-110, -110, 110, 110));
    updateLabelVisibility();
}

void GraphCanvas::refreshItemStyles() {
    const bool denseGraph = edges_.size() > 350;
    const bool hasAnyHighlight =
        !firstDegreeSet_.isEmpty() || !secondDegreeSet_.isEmpty() || !recommendedSet_.isEmpty() ||
        !pathNodeSet_.isEmpty() || !traceWaveNodeDepth_.empty();

    auto makeCosmeticPen = [](const QColor &color, double width) {
        QPen pen(color, width);
        pen.setCosmetic(true);
        return pen;
    };

    // 刷新边样式
    for (const RenderEdge &re : edges_) {
        if (!re.item) {
            continue;
        }
        const QString uId = social_gui::fromUtf8(nodes_[re.uIdx].student.id);
        const QString vId = social_gui::fromUtf8(nodes_[re.vIdx].student.id);
        const QString key = canonicalEdgeKey(uId, vId);

        if (pathEdgeKeys_.contains(key)) {
            re.item->setPen(makeCosmeticPen(QColor(QStringLiteral("#DC2626")), 3.2));
            re.item->setZValue(8.0);
        } else if (traceWaveEdgeKeys_.contains(key)) {
            re.item->setPen(makeCosmeticPen(QColor(QStringLiteral("#F97316")), 2.3));
            re.item->setZValue(6.0);
        } else if (traceVisitedEdgeKeys_.contains(key)) {
            re.item->setPen(makeCosmeticPen(QColor(59, 130, 246, 185), 1.8));
            re.item->setZValue(5.0);
        } else if (!selectedId_.isEmpty() && (uId == selectedId_ || vId == selectedId_)) {
            re.item->setPen(makeCosmeticPen(QColor(37, 99, 235, 220), 2.1));
            re.item->setZValue(4.0);
        } else {
            const int alpha = denseGraph ? (hasAnyHighlight ? 22 : 48) : (hasAnyHighlight ? 58 : 145);
            re.item->setPen(makeCosmeticPen(QColor(148, 163, 184, alpha), denseGraph ? 0.85 : 1.25));
            re.item->setZValue(1.0);
        }
    }

    // 刷新节点样式
    for (const RenderNode &rn : nodes_) {
        if (!rn.item) {
            continue;
        }
        const QString idStr = social_gui::fromUtf8(rn.student.id);
        const std::string idKey(rn.student.id);

        QColor fill(QStringLiteral("#3B82F6"));
        QColor border(QStringLiteral("#1E40AF"));
        double penWidth = 1.4;
        double z = 10.0;

        if (!communityMap_.empty()) {
            const auto it = communityMap_.find(idKey);
            if (it != communityMap_.end()) {
                fill = communityPaletteColor(it->second);
                border = fill.darker(135);
            }
        } else if (rn.student.degree == 0) {
            fill = QColor(QStringLiteral("#94A3B8"));
            border = QColor(QStringLiteral("#475569"));
        } else if (activeMode_ == ViewMode::EgoNetwork) {
            if (rn.hop == 0) {
                fill = QColor(QStringLiteral("#1D4ED8"));
                border = QColor(QStringLiteral("#1E3A8A"));
                penWidth = 2.6;
                z = 16.0;
            } else if (rn.hop == 1) {
                fill = QColor(QStringLiteral("#0EA5E9"));
                border = QColor(QStringLiteral("#0369A1"));
            } else {
                fill = QColor(QStringLiteral("#93C5FD"));
                border = QColor(QStringLiteral("#3B82F6"));
            }
        }

        if (secondDegreeSet_.contains(idStr)) {
            fill = QColor(QStringLiteral("#F59E0B"));
            border = QColor(QStringLiteral("#B45309"));
            penWidth = 2.0;
            z = 13.0;
        }
        if (recommendedSet_.contains(idStr)) {
            fill = QColor(QStringLiteral("#8B5CF6"));
            border = QColor(QStringLiteral("#5B21B6"));
            penWidth = 2.2;
            z = 14.0;
        }
        if (firstDegreeSet_.contains(idStr)) {
            fill = QColor(QStringLiteral("#10B981"));
            border = QColor(QStringLiteral("#047857"));
            penWidth = 2.2;
            z = 15.0;
        }
        const auto waveIt = traceWaveNodeDepth_.find(idKey);
        if (waveIt != traceWaveNodeDepth_.end()) {
            fill = waveColorForDepth(waveIt->second);
            border = fill.darker(140);
            penWidth = 2.4;
            z = 16.0;
        }
        if (pathNodeSet_.contains(idStr)) {
            fill = QColor(QStringLiteral("#EF4444"));
            border = QColor(QStringLiteral("#7F1D1D"));
            penWidth = 2.8;
            z = 18.0;
        }
        if (idStr == highlightAnchorId_ || idStr == selectedId_) {
            border = QColor(QStringLiteral("#0F172A"));
            penWidth = 3.2;
            z = 19.0;
        }

        rn.item->setBrush(QBrush(fill));
        rn.item->setPen(QPen(border, penWidth));
        rn.item->setZValue(z);
    }

    updateLabelVisibility();
}

void GraphCanvas::updateLabelVisibility() {
    const double zoom = view_ ? view_->currentZoom() : 1.0;
    const bool smallGraph = nodes_.size() <= 45;
    const int hubDegreeThreshold = std::max(8, static_cast<int>(std::ceil(maxVisibleDegree_ * 0.72)));

    for (const RenderNode &rn : nodes_) {
        if (!rn.labelItem) {
            continue;
        }
        if (!labelsEnabled_) {
            rn.labelItem->setVisible(false);
            continue;
        }
        const QString idStr = social_gui::fromUtf8(rn.student.id);
        const bool isEmphasized =
            (idStr == selectedId_) || (idStr == egoCenterId_) || (idStr == highlightAnchorId_) ||
            pathNodeSet_.contains(idStr) || recommendedSet_.contains(idStr);
        const bool isTier1Core =
            (activeMode_ == ViewMode::EgoNetwork && rn.hop <= 1 && nodes_.size() <= 140) ||
            (rn.student.degree >= hubDegreeThreshold && zoom >= 0.48);
        const bool isTier2All = smallGraph || (zoom >= 0.88);

        rn.labelItem->setEmphasized(isEmphasized);
        rn.labelItem->setVisible(isEmphasized || isTier1Core || isTier2All);
    }
}

void GraphCanvas::updateZoomIndicator() {
    if (zoomLabel_ && view_) {
        const int pct = static_cast<int>(std::round(view_->currentZoom() * 100.0));
        zoomLabel_->setText(QStringLiteral("%1%").arg(pct));
    }
}

void GraphCanvas::updateLegendAndBanner() {
    if (bannerLabel_) {
        bannerLabel_->setText(currentModeSummary());
    }
    if (centerHintLabel_) {
        if (activeMode_ == ViewMode::EgoNetwork && !egoCenterId_.isEmpty()) {
            centerHintLabel_->setText(QStringLiteral("双击任意节点可切换焦点中心"));
        } else {
            centerHintLabel_->setText(QStringLiteral("滚轮缩放 · 拖拽平移 · 右键节点快捷操作"));
        }
    }
    if (legendLabel_) {
        legendLabel_->setText(QStringLiteral(
            "<span style='color:#1D4ED8;'>●</span> 焦点/普通节点 &nbsp; "
            "<span style='color:#10B981;'>●</span> 1度好友 &nbsp; "
            "<span style='color:#F59E0B;'>●</span> 2度好友 &nbsp; "
            "<span style='color:#8B5CF6;'>●</span> 推荐候选 &nbsp; "
            "<span style='color:#EF4444;'>●</span> 最短路径/传播波 &nbsp; "
            "<span style='color:#94A3B8;'>●</span> 孤立点"
        ));
    }
}

void GraphCanvas::setViewMode(ViewMode mode) {
    requestedMode_ = mode;
    const int idx = modeCombo_->findData(static_cast<int>(mode));
    if (idx >= 0 && modeCombo_->currentIndex() != idx) {
        modeCombo_->blockSignals(true);
        modeCombo_->setCurrentIndex(idx);
        modeCombo_->blockSignals(false);
    }
    reloadGraph(true);
}

void GraphCanvas::focusStudent(const QString &studentId, bool switchToEgoIfLarge) {
    if (!engine_ || studentId.isEmpty()) {
        return;
    }
    SocialStudent check{};
    const QByteArray b = studentId.toUtf8();
    if (social_get_student(engine_, b.constData(), &check) != SOCIAL_OK) {
        return;
    }

    selectedId_ = studentId;
    size_t stuCnt = 0;
    size_t edgeCnt = 0;
    social_engine_stats(engine_, &stuCnt, &edgeCnt);

    const bool needEgoReload =
        (activeMode_ == ViewMode::EgoNetwork) ||
        (switchToEgoIfLarge && stuCnt > kAutoEgoThreshold) ||
        (findNodeIndex(studentId) < 0);

    if (needEgoReload) {
        egoCenterId_ = studentId;
        extraPinnedIds_.clear();
        if (activeMode_ != ViewMode::EgoNetwork && switchToEgoIfLarge) {
            requestedMode_ = ViewMode::EgoNetwork;
            modeCombo_->blockSignals(true);
            modeCombo_->setCurrentIndex(modeCombo_->findData(static_cast<int>(ViewMode::EgoNetwork)));
            modeCombo_->blockSignals(false);
        }
        reloadGraph(false);
    } else {
        refreshItemStyles();
        const int idx = findNodeIndex(studentId);
        if (idx >= 0 && view_) {
            view_->centerOn(nodes_[idx].pos);
        }
    }
    emit studentSelected(selectedId_);
}

void GraphCanvas::focusOnSubgraphNodes(
    const QString &centerId,
    const QVector<QString> &extraNodeIds,
    int egoHops
) {
    if (!engine_ || centerId.isEmpty()) {
        return;
    }
    if (activeMode_ == ViewMode::FullGraph) {
        // 全图模式下所有节点均已在画布上，仅需刷新样式并定位中心
        selectedId_ = centerId;
        refreshItemStyles();
        const int idx = findNodeIndex(centerId);
        if (idx >= 0 && view_) {
            view_->centerOn(nodes_[idx].pos);
        }
        return;
    }

    egoCenterId_ = centerId;
    egoHops_ = std::clamp(egoHops, 1, 2);
    hopsSpin_->blockSignals(true);
    hopsSpin_->setValue(egoHops_);
    hopsSpin_->blockSignals(false);
    extraPinnedIds_ = extraNodeIds;
    reloadGraph(false);
}

void GraphCanvas::selectStudent(const QString &studentId, bool panToNode) {
    selectedId_ = studentId;
    refreshItemStyles();
    if (panToNode) {
        const int idx = findNodeIndex(studentId);
        if (idx >= 0 && view_) {
            view_->centerOn(nodes_[idx].pos);
        }
    }
}

void GraphCanvas::clearHighlights() {
    highlightAnchorId_.clear();
    firstDegreeSet_.clear();
    secondDegreeSet_.clear();
    recommendedSet_.clear();
    clearTraceOverlay();
    refreshItemStyles();
}

void GraphCanvas::setFriendHighlights(
    const QString &anchorId,
    const QSet<QString> &firstDegreeIds,
    const QSet<QString> &secondDegreeIds
) {
    highlightAnchorId_ = anchorId;
    firstDegreeSet_ = firstDegreeIds;
    secondDegreeSet_ = secondDegreeIds;
    recommendedSet_.clear();
    clearTraceOverlay();
    refreshItemStyles();
}

void GraphCanvas::setRecommendedHighlights(
    const QString &anchorId,
    const QSet<QString> &recommendedIds
) {
    highlightAnchorId_ = anchorId;
    firstDegreeSet_.clear();
    secondDegreeSet_.clear();
    recommendedSet_ = recommendedIds;
    clearTraceOverlay();
    refreshItemStyles();
}

void GraphCanvas::setCommunityColoring(
    const std::unordered_map<std::string, int> &studentToCommunity
) {
    communityMap_ = studentToCommunity;
    refreshItemStyles();
}

void GraphCanvas::clearCommunityColoring() {
    communityMap_.clear();
    refreshItemStyles();
}

void GraphCanvas::clearTraceOverlay() {
    pathNodeSet_.clear();
    pathEdgeKeys_.clear();
    traceVisitedEdgeKeys_.clear();
    traceWaveEdgeKeys_.clear();
    traceWaveNodeDepth_.clear();
    refreshItemStyles();
}

void GraphCanvas::addTraceEdge(const QString &uId, const QString &vId, bool isWave) {
    const QString key = canonicalEdgeKey(uId, vId);
    if (isWave) {
        traceWaveEdgeKeys_.insert(key);
    } else {
        traceVisitedEdgeKeys_.insert(key);
    }
    refreshItemStyles();
}

void GraphCanvas::addTraceNode(const QString &studentId, int waveDepth, bool isPathNode) {
    if (isPathNode) {
        pathNodeSet_.insert(studentId);
    } else {
        traceWaveNodeDepth_[studentId.toUtf8().toStdString()] = waveDepth;
    }
    refreshItemStyles();
}

void GraphCanvas::setPathHighlight(const QVector<QString> &orderedPathIds) {
    pathNodeSet_.clear();
    pathEdgeKeys_.clear();
    for (int i = 0; i < orderedPathIds.size(); ++i) {
        pathNodeSet_.insert(orderedPathIds[i]);
        if (i + 1 < orderedPathIds.size()) {
            pathEdgeKeys_.insert(canonicalEdgeKey(orderedPathIds[i], orderedPathIds[i + 1]));
        }
    }
    refreshItemStyles();
}

void GraphCanvas::onModeComboChanged(int index) {
    const auto chosen = static_cast<ViewMode>(modeCombo_->itemData(index).toInt());
    if (chosen == ViewMode::FullGraph && engine_) {
        size_t stuCnt = 0;
        size_t edgeCnt = 0;
        social_engine_stats(engine_, &stuCnt, &edgeCnt);
        if (stuCnt > kAutoEgoThreshold) {
            const auto reply = QMessageBox::warning(
                this,
                QStringLiteral("大规模全图渲染提示"),
                QStringLiteral("当前有 %1 个节点、%2 条边，强制全图渲染可能导致界面卡顿。\n"
                               "建议保持「自动」或「Ego 焦点子图」模式。\n\n确定仍要切换到全图总览吗？")
                    .arg(stuCnt)
                    .arg(edgeCnt),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No
            );
            if (reply != QMessageBox::Yes) {
                modeCombo_->blockSignals(true);
                modeCombo_->setCurrentIndex(modeCombo_->findData(static_cast<int>(requestedMode_)));
                modeCombo_->blockSignals(false);
                return;
            }
        }
    }
    requestedMode_ = chosen;
    reloadGraph(true);
}

void GraphCanvas::onHopsChanged(int value) {
    egoHops_ = value;
    if (activeMode_ == ViewMode::EgoNetwork) {
        reloadGraph(true);
    }
}

void GraphCanvas::onFocusSelectedClicked() {
    if (selectedId_.isEmpty()) {
        return;
    }
    requestedMode_ = ViewMode::EgoNetwork;
    modeCombo_->blockSignals(true);
    modeCombo_->setCurrentIndex(modeCombo_->findData(static_cast<int>(ViewMode::EgoNetwork)));
    modeCombo_->blockSignals(false);
    egoCenterId_ = selectedId_;
    extraPinnedIds_.clear();
    reloadGraph(false);
}

void GraphCanvas::onFitViewClicked() {
    if (!view_ || !scene_) {
        return;
    }
    const QRectF bounds = scene_->itemsBoundingRect();
    if (bounds.isValid() && !bounds.isEmpty()) {
        view_->fitInView(bounds.adjusted(-55, -55, 55, 55), Qt::KeepAspectRatio);
        updateZoomIndicator();
        updateLabelVisibility();
    }
}

void GraphCanvas::onZoomInClicked() {
    if (view_) {
        view_->zoomBy(1.18);
    }
}

void GraphCanvas::onZoomOutClicked() {
    if (view_) {
        view_->zoomBy(1.0 / 1.18);
    }
}

void GraphCanvas::onResetHighlightClicked() {
    clearHighlights();
    clearCommunityColoring();
}

void GraphCanvas::onToggleLabelsClicked() {
    labelsEnabled_ = !labelsEnabled_;
    btnToggleLabels_->setText(
        labelsEnabled_ ? QStringLiteral("标签:开") : QStringLiteral("标签:关")
    );
    updateLabelVisibility();
}

void GraphCanvas::handleNodeClicked(const QString &studentId) {
    selectedId_ = studentId;
    refreshItemStyles();
    emit studentSelected(studentId);
}

void GraphCanvas::handleNodeDoubleClicked(const QString &studentId) {
    emit requestSetEgoCenter(studentId);
    focusStudent(studentId, true);
}

void GraphCanvas::showNodeContextMenu(const QString &studentId, const QPoint &globalPos) {
    handleNodeClicked(studentId);

    QMenu menu(this);
    QAction *actEgo = menu.addAction(QStringLiteral("设为 Ego 焦点中心"));
    QAction *actNeighbors = menu.addAction(QStringLiteral("高亮 1 度与 2 度好友"));
    menu.addSeparator();
    QAction *actSrc = menu.addAction(QStringLiteral("设为最短链起点"));
    QAction *actDst = menu.addAction(QStringLiteral("设为最短链终点"));
    QAction *actRec = menu.addAction(QStringLiteral("查看 Top-K 好友推荐"));

    QAction *picked = menu.exec(globalPos);
    if (!picked) {
        return;
    }
    if (picked == actEgo) {
        requestedMode_ = ViewMode::EgoNetwork;
        modeCombo_->blockSignals(true);
        modeCombo_->setCurrentIndex(modeCombo_->findData(static_cast<int>(ViewMode::EgoNetwork)));
        modeCombo_->blockSignals(false);
        egoCenterId_ = studentId;
        extraPinnedIds_.clear();
        reloadGraph(false);
        emit requestSetEgoCenter(studentId);
    } else if (picked == actNeighbors) {
        emit requestHighlightNeighborhood(studentId);
    } else if (picked == actSrc) {
        emit requestSetPathSource(studentId);
    } else if (picked == actDst) {
        emit requestSetPathTarget(studentId);
    } else if (picked == actRec) {
        emit requestShowRecommend(studentId);
    }
}

int GraphCanvas::findNodeIndex(const QString &studentId) const {
    const auto it = idToRenderIdx_.find(studentId.toUtf8().toStdString());
    return (it == idToRenderIdx_.end()) ? -1 : it->second;
}

QColor GraphCanvas::communityPaletteColor(int communityId) const {
    static const char *kPalette[] = {
        "#2563EB", "#10B981", "#F59E0B", "#EF4444", "#8B5CF6", "#06B6D4", "#EC4899", "#84CC16",
        "#F97316", "#6366F1", "#14B8A6", "#E11D48", "#A855F7", "#0EA5E9", "#D97706", "#22C55E"
    };
    const int idx = (communityId < 0) ? 0 : (communityId % 16);
    return QColor(QString::fromLatin1(kPalette[idx]));
}

double GraphCanvas::nodeRadiusForDegree(int degree, bool isCenter) const {
    const double base = 8.5 + std::sqrt(static_cast<double>(std::max(0, degree))) * 1.9;
    const double clamped = std::clamp(base, 8.5, 21.0);
    return isCenter ? std::max(clamped + 3.0, 16.0) : clamped;
}
