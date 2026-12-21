#include "DataPanel.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <cstring>

DataPanel::DataPanel(QWidget *parent) : QWidget(parent) {
    setupUi();
}

void DataPanel::setupUi() {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(10, 10, 10, 10);
    root->setSpacing(10);

    // 1. 检索与 O(1) 哈希精确查询
    auto *searchGroup = new QGroupBox(QStringLiteral("学生检索与浏览（哈希索引 / 分页）"), this);
    auto *searchVBox = new QVBoxLayout(searchGroup);
    searchVBox->setSpacing(6);

    auto *searchRow = new QHBoxLayout();
    searchEdit_ = new QLineEdit(searchGroup);
    searchEdit_->setPlaceholderText(QStringLiteral("输入学号 / 姓名 / 专业关键词..."));
    connect(searchEdit_, &QLineEdit::returnPressed, this, &DataPanel::onSearchClicked);
    searchRow->addWidget(searchEdit_, 1);

    auto *btnSearch = new QPushButton(QStringLiteral("关键词搜索"), searchGroup);
    btnSearch->setProperty("variant", QStringLiteral("primary"));
    connect(btnSearch, &QPushButton::clicked, this, &DataPanel::onSearchClicked);
    searchRow->addWidget(btnSearch);

    auto *btnExact = new QPushButton(QStringLiteral("学号精查"), searchGroup);
    btnExact->setToolTip(QStringLiteral("调用 social_get_student（链地址哈希表 O(1)）"));
    connect(btnExact, &QPushButton::clicked, this, &DataPanel::onExactLookupClicked);
    searchRow->addWidget(btnExact);

    auto *btnReset = new QPushButton(QStringLiteral("全部"), searchGroup);
    connect(btnReset, &QPushButton::clicked, this, &DataPanel::onResetSearchClicked);
    searchRow->addWidget(btnReset);
    searchVBox->addLayout(searchRow);

    // 表格（严格禁用 Qt 排序，忠实展示纯 C 核心返回顺序）
    table_ = new QTableWidget(0, 6, searchGroup);
    table_->setHorizontalHeaderLabels({
        QStringLiteral("学号"),
        QStringLiteral("姓名"),
        QStringLiteral("性别"),
        QStringLiteral("专业 / 大类"),
        QStringLiteral("年级"),
        QStringLiteral("好友数")
    });
    table_->setSortingEnabled(false);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->verticalHeader()->setVisible(false);
    table_->verticalHeader()->setDefaultSectionSize(28);
    table_->horizontalHeader()->setStretchLastSection(false);
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);

    connect(table_, &QTableWidget::itemSelectionChanged,
            this, &DataPanel::onTableSelectionChanged);
    connect(table_, &QTableWidget::cellDoubleClicked,
            this, &DataPanel::onTableCellDoubleClicked);
    searchVBox->addWidget(table_, 1);

    // 分页与 CRUD 操作条
    auto *pageRow = new QHBoxLayout();
    btnPrevPage_ = new QPushButton(QStringLiteral("上一页"), searchGroup);
    connect(btnPrevPage_, &QPushButton::clicked, this, &DataPanel::onPrevPageClicked);
    pageRow->addWidget(btnPrevPage_);

    pageInfoLabel_ = new QLabel(QStringLiteral("第 1/1 页（共 0 人）"), searchGroup);
    pageInfoLabel_->setObjectName(QStringLiteral("mutedText"));
    pageRow->addWidget(pageInfoLabel_, 1);

    btnNextPage_ = new QPushButton(QStringLiteral("下一页"), searchGroup);
    connect(btnNextPage_, &QPushButton::clicked, this, &DataPanel::onNextPageClicked);
    pageRow->addWidget(btnNextPage_);
    searchVBox->addLayout(pageRow);

    auto *crudRow = new QHBoxLayout();
    auto *btnAdd = new QPushButton(QStringLiteral("+ 新增学生"), searchGroup);
    btnAdd->setProperty("variant", QStringLiteral("primary"));
    connect(btnAdd, &QPushButton::clicked, this, &DataPanel::onAddStudentClicked);
    crudRow->addWidget(btnAdd);

    btnEditStudent_ = new QPushButton(QStringLiteral("编辑选中"), searchGroup);
    btnEditStudent_->setEnabled(false);
    connect(btnEditStudent_, &QPushButton::clicked, this, &DataPanel::onEditStudentClicked);
    crudRow->addWidget(btnEditStudent_);

    btnDeleteStudent_ = new QPushButton(QStringLiteral("删除选中"), searchGroup);
    btnDeleteStudent_->setProperty("variant", QStringLiteral("danger"));
    btnDeleteStudent_->setEnabled(false);
    connect(btnDeleteStudent_, &QPushButton::clicked, this, &DataPanel::onDeleteStudentClicked);
    crudRow->addWidget(btnDeleteStudent_);

    auto *btnLocate = new QPushButton(QStringLiteral("在画布定位"), searchGroup);
    connect(btnLocate, &QPushButton::clicked, this, [this]() {
        const QString id = currentTableStudentId();
        if (!id.isEmpty()) {
            emit studentFocusRequested(id);
        }
    });
    crudRow->addWidget(btnLocate);
    searchVBox->addLayout(crudRow);

    root->addWidget(searchGroup, 1);

    // 2. 好友关系维护（无向边增删与查重）
    auto *edgeGroup = new QGroupBox(QStringLiteral("好友关系维护（无向邻接表）"), this);
    auto *edgeLayout = new QVBoxLayout(edgeGroup);
    edgeLayout->setSpacing(6);

    auto *idRow = new QHBoxLayout();
    edgeIdAEdit_ = new QLineEdit(edgeGroup);
    edgeIdAEdit_->setPlaceholderText(QStringLiteral("学生 A 学号"));
    idRow->addWidget(edgeIdAEdit_, 1);

    auto *dashLbl = new QLabel(QStringLiteral("↔"), edgeGroup);
    idRow->addWidget(dashLbl);

    edgeIdBEdit_ = new QLineEdit(edgeGroup);
    edgeIdBEdit_->setPlaceholderText(QStringLiteral("学生 B 学号"));
    idRow->addWidget(edgeIdBEdit_, 1);
    edgeLayout->addLayout(idRow);

    auto *edgeBtnRow = new QHBoxLayout();
    auto *btnFillA = new QPushButton(QStringLiteral("选中→A"), edgeGroup);
    connect(btnFillA, &QPushButton::clicked, this, [this]() {
        if (!currentSelectedId_.isEmpty()) {
            edgeIdAEdit_->setText(currentSelectedId_);
        }
    });
    edgeBtnRow->addWidget(btnFillA);

    auto *btnFillB = new QPushButton(QStringLiteral("选中→B"), edgeGroup);
    connect(btnFillB, &QPushButton::clicked, this, [this]() {
        if (!currentSelectedId_.isEmpty()) {
            edgeIdBEdit_->setText(currentSelectedId_);
        }
    });
    edgeBtnRow->addWidget(btnFillB);

    auto *btnAddEdge = new QPushButton(QStringLiteral("添加好友"), edgeGroup);
    btnAddEdge->setProperty("variant", QStringLiteral("primary"));
    connect(btnAddEdge, &QPushButton::clicked, this, &DataPanel::onAddFriendshipClicked);
    edgeBtnRow->addWidget(btnAddEdge);

    auto *btnRemoveEdge = new QPushButton(QStringLiteral("断开好友"), edgeGroup);
    btnRemoveEdge->setProperty("variant", QStringLiteral("danger"));
    connect(btnRemoveEdge, &QPushButton::clicked, this, &DataPanel::onRemoveFriendshipClicked);
    edgeBtnRow->addWidget(btnRemoveEdge);

    auto *btnCheckEdge = new QPushButton(QStringLiteral("查关系"), edgeGroup);
    connect(btnCheckEdge, &QPushButton::clicked, this, &DataPanel::onCheckFriendshipClicked);
    edgeBtnRow->addWidget(btnCheckEdge);
    edgeLayout->addLayout(edgeBtnRow);

    edgeResultLabel_ = new QLabel(QStringLiteral("提示：可先在画布或表格点击节点，再用「选中→A / B」快速填入。"), edgeGroup);
    edgeResultLabel_->setObjectName(QStringLiteral("mutedText"));
    edgeResultLabel_->setWordWrap(true);
    edgeLayout->addWidget(edgeResultLabel_);

    root->addWidget(edgeGroup, 0);
}

void DataPanel::setEngine(SocialEngine *engine) {
    engine_ = engine;
}

void DataPanel::setSelectedStudentId(const QString &studentId) {
    currentSelectedId_ = studentId;
    if (!studentId.isEmpty() && edgeIdAEdit_->text().trimmed().isEmpty()) {
        edgeIdAEdit_->setText(studentId);
    }
}

void DataPanel::refresh() {
    if (!engine_) {
        table_->setRowCount(0);
        pageInfoLabel_->setText(QStringLiteral("未连接核心引擎"));
        btnPrevPage_->setEnabled(false);
        btnNextPage_->setEnabled(false);
        return;
    }

    size_t totalStudents = 0;
    size_t totalEdges = 0;
    social_engine_stats(engine_, &totalStudents, &totalEdges);

    if (inSearchMode_) {
        social_gui::StudentListGuard result;
        const QByteArray kwBytes = activeKeyword_.toUtf8();
        const SocialStatus st = social_search_students(engine_, kwBytes.constData(), result.ptr());
        if (st != SOCIAL_OK) {
            pageInfoLabel_->setText(QStringLiteral("搜索失败：%1").arg(social_gui::statusText(st)));
            table_->setRowCount(0);
            return;
        }
        // 大规模关键词匹配过多时仅渲染前 300 条防止表格卡顿
        const size_t shown = result->count > 300 ? 300 : result->count;
        populateTable(result->items, shown);
        pageInfoLabel_->setText(
            result->count > shown
                ? QStringLiteral("搜索「%1」命中 %2 人（仅展示前 %3 条，请细化关键词）")
                      .arg(activeKeyword_)
                      .arg(result->count)
                      .arg(shown)
                : QStringLiteral("搜索「%1」命中 %2 人").arg(activeKeyword_).arg(result->count)
        );
        btnPrevPage_->setEnabled(false);
        btnNextPage_->setEnabled(false);
        return;
    }

    const size_t totalPages = (totalStudents == 0) ? 1 : ((totalStudents + kPageSize - 1) / kPageSize);
    if (currentPage_ >= totalPages) {
        currentPage_ = totalPages - 1;
    }

    social_gui::StudentListGuard pageList;
    const size_t offset = currentPage_ * kPageSize;
    if (social_list_students(engine_, offset, kPageSize, pageList.ptr()) == SOCIAL_OK) {
        populateTable(pageList->items, pageList->count);
    } else {
        table_->setRowCount(0);
    }

    pageInfoLabel_->setText(
        QStringLiteral("第 %1 / %2 页（共 %3 人）")
            .arg(currentPage_ + 1)
            .arg(totalPages)
            .arg(totalStudents)
    );
    btnPrevPage_->setEnabled(currentPage_ > 0);
    btnNextPage_->setEnabled(currentPage_ + 1 < totalPages);
}

void DataPanel::populateTable(const SocialStudent *items, size_t count) {
    table_->blockSignals(true);
    table_->setRowCount(static_cast<int>(count));
    for (size_t i = 0; i < count; ++i) {
        const int row = static_cast<int>(i);
        const SocialStudent &s = items[i];
        table_->setItem(row, 0, new QTableWidgetItem(social_gui::fromUtf8(s.id)));
        table_->setItem(row, 1, new QTableWidgetItem(social_gui::fromUtf8(s.name)));
        table_->setItem(row, 2, new QTableWidgetItem(social_gui::fromUtf8(s.gender)));
        table_->setItem(row, 3, new QTableWidgetItem(social_gui::fromUtf8(s.major)));
        table_->setItem(row, 4, new QTableWidgetItem(QString::number(s.grade)));
        table_->setItem(row, 5, new QTableWidgetItem(QString::number(s.degree)));
    }
    table_->blockSignals(false);
    btnEditStudent_->setEnabled(false);
    btnDeleteStudent_->setEnabled(false);
}

QString DataPanel::currentTableStudentId() const {
    const int row = table_->currentRow();
    if (row < 0 || row >= table_->rowCount()) {
        return QString();
    }
    const QTableWidgetItem *item = table_->item(row, 0);
    return item ? item->text() : QString();
}

void DataPanel::onSearchClicked() {
    const QString kw = searchEdit_->text().trimmed();
    if (kw.isEmpty()) {
        onResetSearchClicked();
        return;
    }
    inSearchMode_ = true;
    activeKeyword_ = kw;
    refresh();
}

void DataPanel::onExactLookupClicked() {
    if (!engine_) {
        return;
    }
    const QString id = searchEdit_->text().trimmed();
    if (id.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("学号精查"), QStringLiteral("请先在搜索框中输入完整学号。"));
        return;
    }

    SocialStudent stu{};
    const QByteArray bytes = id.toUtf8();
    const SocialStatus st = social_get_student(engine_, bytes.constData(), &stu);
    if (st != SOCIAL_OK) {
        QMessageBox::information(
            this,
            QStringLiteral("学号精查结果"),
            QStringLiteral("未找到学号「%1」（%2）。").arg(id, social_gui::statusText(st))
        );
        return;
    }

    inSearchMode_ = true;
    activeKeyword_ = id;
    populateTable(&stu, 1);
    pageInfoLabel_->setText(QStringLiteral("O(1) 哈希精确命中：学号 %1").arg(id));
    btnPrevPage_->setEnabled(false);
    btnNextPage_->setEnabled(false);
    table_->selectRow(0);
    emit studentFocusRequested(id);
    emit statusMessage(QStringLiteral("哈希查找命中：%1（%2）").arg(id, social_gui::fromUtf8(stu.name)));
}

void DataPanel::onResetSearchClicked() {
    searchEdit_->clear();
    inSearchMode_ = false;
    activeKeyword_.clear();
    currentPage_ = 0;
    refresh();
}

void DataPanel::onPrevPageClicked() {
    if (currentPage_ > 0) {
        --currentPage_;
        refresh();
    }
}

void DataPanel::onNextPageClicked() {
    ++currentPage_;
    refresh();
}

bool DataPanel::openStudentEditorDialog(const SocialStudent *initial, SocialStudent *outStudent) {
    const bool isEdit = (initial != nullptr);
    QDialog dlg(this);
    dlg.setWindowTitle(isEdit ? QStringLiteral("编辑学生信息") : QStringLiteral("新增学生"));
    dlg.setMinimumWidth(360);

    auto *layout = new QVBoxLayout(&dlg);
    auto *form = new QFormLayout();

    auto *idEdit = new QLineEdit(&dlg);
    auto *nameEdit = new QLineEdit(&dlg);
    auto *genderCombo = new QComboBox(&dlg);
    genderCombo->addItems({QStringLiteral("M"), QStringLiteral("F"), QStringLiteral("Other")});
    auto *majorEdit = new QLineEdit(&dlg);
    auto *gradeSpin = new QSpinBox(&dlg);
    gradeSpin->setRange(2018, 2032);
    gradeSpin->setValue(2025);

    if (isEdit) {
        idEdit->setText(social_gui::fromUtf8(initial->id));
        idEdit->setReadOnly(true);
        nameEdit->setText(social_gui::fromUtf8(initial->name));
        const int gIdx = genderCombo->findText(social_gui::fromUtf8(initial->gender));
        if (gIdx >= 0) {
            genderCombo->setCurrentIndex(gIdx);
        }
        majorEdit->setText(social_gui::fromUtf8(initial->major));
        gradeSpin->setValue(initial->grade);
    } else {
        idEdit->setPlaceholderText(QStringLiteral("如 26281999 或 S099"));
        nameEdit->setPlaceholderText(QStringLiteral("请输入姓名"));
        majorEdit->setPlaceholderText(QStringLiteral("如 计算机科学与技术 / 计算机类"));
    }

    form->addRow(QStringLiteral("学号 (主键)："), idEdit);
    form->addRow(QStringLiteral("姓名："), nameEdit);
    form->addRow(QStringLiteral("性别："), genderCombo);
    form->addRow(QStringLiteral("专业 / 大类："), majorEdit);
    form->addRow(QStringLiteral("年级："), gradeSpin);
    layout->addLayout(form);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("确定"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    while (dlg.exec() == QDialog::Accepted) {
        const QString id = idEdit->text().trimmed();
        const QString name = nameEdit->text().trimmed();
        const QString major = majorEdit->text().trimmed();
        if (id.isEmpty() || name.isEmpty() || major.isEmpty()) {
            QMessageBox::warning(&dlg, QStringLiteral("输入不完整"), QStringLiteral("学号、姓名与专业均不能为空。"));
            continue;
        }
        if (id.contains(QLatin1Char(',')) || name.contains(QLatin1Char(',')) ||
            major.contains(QLatin1Char(','))) {
            QMessageBox::warning(&dlg, QStringLiteral("格式非法"), QStringLiteral("字段中不能包含英文逗号（,），以保护 CSV 导出格式。"));
            continue;
        }

        std::memset(outStudent, 0, sizeof(*outStudent));
        social_gui::copyToFixedBuf(outStudent->id, SOCIAL_MAX_ID_LEN, id);
        social_gui::copyToFixedBuf(outStudent->name, SOCIAL_MAX_NAME_LEN, name);
        social_gui::copyToFixedBuf(outStudent->gender, SOCIAL_MAX_GENDER_LEN, genderCombo->currentText());
        social_gui::copyToFixedBuf(outStudent->major, SOCIAL_MAX_MAJOR_LEN, major);
        outStudent->grade = gradeSpin->value();
        outStudent->degree = 0;
        return true;
    }
    return false;
}

void DataPanel::onAddStudentClicked() {
    if (!engine_) {
        return;
    }
    SocialStudent stu{};
    if (!openStudentEditorDialog(nullptr, &stu)) {
        return;
    }
    const SocialStatus st = social_add_student(engine_, &stu);
    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("新增学生失败"),
            QStringLiteral("操作失败：%1").arg(social_gui::statusText(st))
        );
        return;
    }

    const QString idStr = social_gui::fromUtf8(stu.id);
    emit dataMutated(QStringLiteral("已新增学生：%1（%2）").arg(idStr, social_gui::fromUtf8(stu.name)));
    emit studentFocusRequested(idStr);
}

void DataPanel::onEditStudentClicked() {
    if (!engine_) {
        return;
    }
    const QString id = currentTableStudentId();
    if (id.isEmpty()) {
        return;
    }

    SocialStudent existing{};
    const QByteArray bytes = id.toUtf8();
    if (social_get_student(engine_, bytes.constData(), &existing) != SOCIAL_OK) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("所选学生已不存在。"));
        refresh();
        return;
    }

    SocialStudent updated{};
    if (!openStudentEditorDialog(&existing, &updated)) {
        return;
    }
    const SocialStatus st = social_update_student(engine_, &updated);
    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("更新失败"),
            QStringLiteral("更新学生信息失败：%1").arg(social_gui::statusText(st))
        );
        return;
    }

    emit dataMutated(QStringLiteral("已更新学生 %1 信息").arg(id));
}

void DataPanel::onDeleteStudentClicked() {
    if (!engine_) {
        return;
    }
    const QString id = currentTableStudentId();
    if (id.isEmpty()) {
        return;
    }

    const auto reply = QMessageBox::question(
        this,
        QStringLiteral("确认删除学生"),
        QStringLiteral("确定删除学生「%1」吗？\n其所有关联好友边也将一并安全清除。").arg(id)
    );
    if (reply != QMessageBox::Yes) {
        return;
    }

    const QByteArray bytes = id.toUtf8();
    const SocialStatus st = social_remove_student(engine_, bytes.constData());
    if (st != SOCIAL_OK) {
        QMessageBox::warning(
            this,
            QStringLiteral("删除失败"),
            QStringLiteral("删除学生失败：%1").arg(social_gui::statusText(st))
        );
        return;
    }

    emit dataMutated(QStringLiteral("已删除学生 %1 及其全部关联边").arg(id));
}

void DataPanel::onAddFriendshipClicked() {
    if (!engine_) {
        return;
    }
    const QString a = edgeIdAEdit_->text().trimmed();
    const QString b = edgeIdBEdit_->text().trimmed();
    if (a.isEmpty() || b.isEmpty()) {
        edgeResultLabel_->setText(QStringLiteral("请填写完整的学生 A 与学生 B 学号。"));
        return;
    }

    const QByteArray ba = a.toUtf8();
    const QByteArray bb = b.toUtf8();
    const SocialStatus st = social_add_friendship(engine_, ba.constData(), bb.constData());
    if (st != SOCIAL_OK) {
        edgeResultLabel_->setText(
            QStringLiteral("添加失败（%1 ↔ %2）：%3").arg(a, b, social_gui::statusText(st))
        );
        return;
    }

    edgeResultLabel_->setText(QStringLiteral("已建立好友关系：%1 ↔ %2").arg(a, b));
    emit dataMutated(QStringLiteral("已添加好友边 %1 ↔ %2").arg(a, b));
}

void DataPanel::onRemoveFriendshipClicked() {
    if (!engine_) {
        return;
    }
    const QString a = edgeIdAEdit_->text().trimmed();
    const QString b = edgeIdBEdit_->text().trimmed();
    if (a.isEmpty() || b.isEmpty()) {
        edgeResultLabel_->setText(QStringLiteral("请填写完整的学生 A 与学生 B 学号。"));
        return;
    }

    const QByteArray ba = a.toUtf8();
    const QByteArray bb = b.toUtf8();
    const SocialStatus st = social_remove_friendship(engine_, ba.constData(), bb.constData());
    if (st != SOCIAL_OK) {
        edgeResultLabel_->setText(
            QStringLiteral("断开失败（%1 ↔ %2）：%3").arg(a, b, social_gui::statusText(st))
        );
        return;
    }

    edgeResultLabel_->setText(QStringLiteral("已断开好友关系：%1 ↔ %2").arg(a, b));
    emit dataMutated(QStringLiteral("已移除好友边 %1 ↔ %2").arg(a, b));
}

void DataPanel::onCheckFriendshipClicked() {
    if (!engine_) {
        return;
    }
    const QString a = edgeIdAEdit_->text().trimmed();
    const QString b = edgeIdBEdit_->text().trimmed();
    if (a.isEmpty() || b.isEmpty()) {
        edgeResultLabel_->setText(QStringLiteral("请填写完整的学生 A 与学生 B 学号。"));
        return;
    }

    int connected = 0;
    const QByteArray ba = a.toUtf8();
    const QByteArray bb = b.toUtf8();
    const SocialStatus st = social_has_friendship(engine_, ba.constData(), bb.constData(), &connected);
    if (st != SOCIAL_OK) {
        edgeResultLabel_->setText(
            QStringLiteral("查询失败：%1").arg(social_gui::statusText(st))
        );
        return;
    }

    edgeResultLabel_->setText(
        connected
            ? QStringLiteral("查询结果：%1 与 %2 当前【互为好友】").arg(a, b)
            : QStringLiteral("查询结果：%1 与 %2 当前【非直接好友】").arg(a, b)
    );
}

void DataPanel::onTableSelectionChanged() {
    const QString id = currentTableStudentId();
    const bool hasSelection = !id.isEmpty();
    btnEditStudent_->setEnabled(hasSelection);
    btnDeleteStudent_->setEnabled(hasSelection);
    if (hasSelection) {
        currentSelectedId_ = id;
        emit studentSelected(id);
    }
}

void DataPanel::onTableCellDoubleClicked(int row, int col) {
    Q_UNUSED(row);
    Q_UNUSED(col);
    onEditStudentClicked();
}
