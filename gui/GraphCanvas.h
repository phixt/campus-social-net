#pragma once

#include "SocialGuards.h"

#include <QColor>
#include <QPointF>
#include <QSet>
#include <QString>
#include <QVector>
#include <QWidget>

#include <string>
#include <unordered_map>

class QComboBox;
class QGraphicsEllipseItem;
class QGraphicsLineItem;
class QGraphicsScene;
class QGraphicsSimpleTextItem;
class QGraphicsView;
class QLabel;
class QPushButton;
class QSpinBox;

/*
 * 交互式关系图画布（L4 表现层）：
 * - 所有图数据（节点、边、Ego 子图、1/2 度好友、度数 Top-1）均通过 social_api.h 获取；
 * - 内部 unordered_map 仅用于 UI 图元句柄与 2D 屏幕坐标查找，不承担任何业务数据结构或图算法。
 */
class GraphCanvas : public QWidget {
    Q_OBJECT

public:
    enum class ViewMode {
        Auto = 0,
        FullGraph = 1,
        EgoNetwork = 2
    };

    explicit GraphCanvas(QWidget *parent = nullptr);
    ~GraphCanvas() override = default;

    void setEngine(SocialEngine *engine);
    void reloadGraph(bool autoPickCenterIfNeeded = true);

    void setViewMode(ViewMode mode);
    ViewMode effectiveViewMode() const;
    QString currentModeSummary() const;

    void focusStudent(const QString &studentId, bool switchToEgoIfLarge = true);
    void focusOnSubgraphNodes(
        const QString &centerId,
        const QVector<QString> &extraNodeIds,
        int egoHops = 1
    );
    void selectStudent(const QString &studentId, bool panToNode = false);
    QString selectedStudentId() const { return selectedId_; }
    QString egoCenterId() const { return egoCenterId_; }

    // 视觉高亮接口（供右侧各面板与动画播放器调用）
    void clearHighlights();
    void setFriendHighlights(
        const QString &anchorId,
        const QSet<QString> &firstDegreeIds,
        const QSet<QString> &secondDegreeIds
    );
    void setRecommendedHighlights(const QString &anchorId, const QSet<QString> &recommendedIds);
    void setCommunityColoring(const std::unordered_map<std::string, int> &studentToCommunity);
    void clearCommunityColoring();

    // 轨迹动画叠加层接口（供 Step 4 最短链 & 消息传播 Trace 逐帧渲染）
    void clearTraceOverlay();
    void addTraceEdge(const QString &uId, const QString &vId, bool isWave);
    void addTraceNode(const QString &studentId, int waveDepth, bool isPathNode);
    void setPathHighlight(const QVector<QString> &orderedPathIds);

signals:
    void studentSelected(const QString &studentId);
    void requestSetEgoCenter(const QString &studentId);
    void requestHighlightNeighborhood(const QString &studentId);
    void requestSetPathSource(const QString &studentId);
    void requestSetPathTarget(const QString &studentId);
    void requestShowRecommend(const QString &studentId);
    void viewSummaryChanged(const QString &summary);

private slots:
    void onModeComboChanged(int index);
    void onHopsChanged(int value);
    void onFocusSelectedClicked();
    void onFitViewClicked();
    void onZoomInClicked();
    void onZoomOutClicked();
    void onResetHighlightClicked();
    void onToggleLabelsClicked();

private:
    class CanvasView;
    class NodeItem;
    class LabelItem;

    struct RenderNode {
        SocialStudent student{};
        QPointF pos;
        int hop = -1; // Ego 模式：0=中心, 1=1度, 2=2度, 3=路径补充
        NodeItem *item = nullptr;
        LabelItem *labelItem = nullptr;
    };

    struct RenderEdge {
        int uIdx = -1;
        int vIdx = -1;
        QGraphicsLineItem *item = nullptr;
    };

    void setupUi();
    QString pickDefaultCenterId() const;
    void loadFullGraphData();
    void loadEgoGraphData(const QString &centerId, int hops, const QVector<QString> &extraIds);
    void computeFullGraphLayout();
    void computeSmallForceLayout();
    void computeClusteredLayout();
    void computeEgoConcentricLayout();
    void rebuildSceneItems();
    void refreshItemStyles();
    void updateLabelVisibility();
    void updateZoomIndicator();
    void updateLegendAndBanner();
    void showNodeContextMenu(const QString &studentId, const QPoint &globalPos);
    void handleNodeClicked(const QString &studentId);
    void handleNodeDoubleClicked(const QString &studentId);

    int findNodeIndex(const QString &studentId) const;
    QColor communityPaletteColor(int communityId) const;
    double nodeRadiusForDegree(int degree, bool isCenter) const;

    SocialEngine *engine_ = nullptr;
    ViewMode requestedMode_ = ViewMode::Auto;
    ViewMode activeMode_ = ViewMode::FullGraph;
    int egoHops_ = 2;
    bool labelsEnabled_ = true;
    int maxVisibleDegree_ = 0;

    QString egoCenterId_;
    QString selectedId_;
    QString highlightAnchorId_;
    QSet<QString> firstDegreeSet_;
    QSet<QString> secondDegreeSet_;
    QSet<QString> recommendedSet_;
    std::unordered_map<std::string, int> communityMap_;

    // 动画轨迹视觉状态
    QSet<QString> pathNodeSet_;
    QSet<QString> pathEdgeKeys_;
    QSet<QString> traceVisitedEdgeKeys_;
    QSet<QString> traceWaveEdgeKeys_;
    std::unordered_map<std::string, int> traceWaveNodeDepth_;

    // 当前渲染图数据（仅 UI 呈现状态）
    QVector<RenderNode> nodes_;
    QVector<RenderEdge> edges_;
    std::unordered_map<std::string, int> idToRenderIdx_;
    QVector<QString> extraPinnedIds_;

    // UI 控件
    QComboBox *modeCombo_ = nullptr;
    QSpinBox *hopsSpin_ = nullptr;
    QLabel *centerHintLabel_ = nullptr;
    QPushButton *btnFocusSelected_ = nullptr;
    QPushButton *btnToggleLabels_ = nullptr;
    QLabel *zoomLabel_ = nullptr;
    QLabel *bannerLabel_ = nullptr;
    QLabel *legendLabel_ = nullptr;
    QGraphicsScene *scene_ = nullptr;
    CanvasView *view_ = nullptr;
};
