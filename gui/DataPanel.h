#pragma once

#include "SocialGuards.h"

#include <QString>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

/*
 * Tab 1：数据管理与 CRUD 面板（成员 A 模块联调验收）
 * 严格仅通过 social_api.h 调用 C 引擎完成检索、分页、CRUD 与好友边维护。
 */
class DataPanel : public QWidget {
    Q_OBJECT

public:
    explicit DataPanel(QWidget *parent = nullptr);
    ~DataPanel() override = default;

    void setEngine(SocialEngine *engine);
    void refresh();
    void setSelectedStudentId(const QString &studentId);

signals:
    void studentSelected(const QString &studentId);
    void studentFocusRequested(const QString &studentId);
    void dataMutated(const QString &reason);
    void statusMessage(const QString &message);

private slots:
    void onSearchClicked();
    void onExactLookupClicked();
    void onResetSearchClicked();
    void onPrevPageClicked();
    void onNextPageClicked();
    void onAddStudentClicked();
    void onEditStudentClicked();
    void onDeleteStudentClicked();
    void onAddFriendshipClicked();
    void onRemoveFriendshipClicked();
    void onCheckFriendshipClicked();
    void onTableSelectionChanged();
    void onTableCellDoubleClicked(int row, int col);

private:
    void setupUi();
    void populateTable(const SocialStudent *items, size_t count);
    QString currentTableStudentId() const;
    bool openStudentEditorDialog(const SocialStudent *initial, SocialStudent *outStudent);

    SocialEngine *engine_ = nullptr;
    size_t currentPage_ = 0;
    static constexpr size_t kPageSize = 50;
    bool inSearchMode_ = false;
    QString activeKeyword_;
    QString currentSelectedId_;

    QLineEdit *searchEdit_ = nullptr;
    QTableWidget *table_ = nullptr;
    QPushButton *btnPrevPage_ = nullptr;
    QPushButton *btnNextPage_ = nullptr;
    QLabel *pageInfoLabel_ = nullptr;
    QPushButton *btnEditStudent_ = nullptr;
    QPushButton *btnDeleteStudent_ = nullptr;

    QLineEdit *edgeIdAEdit_ = nullptr;
    QLineEdit *edgeIdBEdit_ = nullptr;
    QLabel *edgeResultLabel_ = nullptr;
};
