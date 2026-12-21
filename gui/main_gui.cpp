#include "MainWindow.h"

#include <QApplication>
#include <QFont>

namespace {

QString buildAppStyleSheet() {
    return QStringLiteral(R"(
        QMainWindow, QDialog {
            background-color: #F4F6FA;
            color: #1E293B;
        }
        QMenuBar {
            background-color: #FFFFFF;
            border-bottom: 1px solid #E2E8F0;
            padding: 2px 6px;
        }
        QMenuBar::item {
            padding: 4px 10px;
            border-radius: 4px;
        }
        QMenuBar::item:selected {
            background-color: #EFF6FF;
            color: #1D4ED8;
        }
        QToolBar#mainToolBar {
            background-color: #FFFFFF;
            border-bottom: 1px solid #E2E8F0;
            padding: 6px 10px;
            spacing: 6px;
        }
        QLabel#toolbarHint {
            color: #475569;
            font-weight: 600;
        }
        QLabel#datasetBadge {
            background-color: #EFF6FF;
            color: #1D4ED8;
            border: 1px solid #BFDBFE;
            border-radius: 12px;
            padding: 4px 10px;
            font-weight: 600;
        }
        QFrame#panelCard, QFrame#selectionCard {
            background-color: #FFFFFF;
            border: 1px solid #E2E8F0;
            border-radius: 8px;
        }
        QLabel#placeholderLabel {
            color: #64748B;
            font-size: 14px;
            line-height: 1.6;
        }
        QLabel#sectionTitle {
            font-size: 15px;
            font-weight: 700;
            color: #0F172A;
        }
        QLabel#mutedText {
            color: #64748B;
        }
        QPushButton {
            background-color: #FFFFFF;
            color: #1E293B;
            border: 1px solid #CBD5E1;
            border-radius: 6px;
            padding: 5px 12px;
            font-weight: 500;
        }
        QPushButton:hover {
            background-color: #F8FAFC;
            border-color: #94A3B8;
        }
        QPushButton:pressed {
            background-color: #E2E8F0;
        }
        QPushButton:disabled {
            background-color: #F1F5F9;
            color: #94A3B8;
            border-color: #E2E8F0;
        }
        QPushButton[variant="primary"] {
            background-color: #2563EB;
            color: #FFFFFF;
            border: 1px solid #1D4ED8;
        }
        QPushButton[variant="primary"]:hover {
            background-color: #1D4ED8;
        }
        QPushButton[variant="danger"] {
            background-color: #FEF2F2;
            color: #B91C1C;
            border: 1px solid #FECACA;
        }
        QPushButton[variant="danger"]:hover {
            background-color: #FEE2E2;
            border-color: #FCA5A5;
        }
        QTabWidget#featureTabs::pane {
            background-color: #FFFFFF;
            border: 1px solid #E2E8F0;
            border-radius: 8px;
            top: -1px;
        }
        QTabBar::tab {
            background-color: #E2E8F0;
            color: #475569;
            padding: 8px 16px;
            margin-right: 4px;
            border-top-left-radius: 6px;
            border-top-right-radius: 6px;
            font-weight: 600;
        }
        QTabBar::tab:selected {
            background-color: #FFFFFF;
            color: #1D4ED8;
            border: 1px solid #E2E8F0;
            border-bottom: 2px solid #2563EB;
        }
        QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
            background-color: #FFFFFF;
            border: 1px solid #CBD5E1;
            border-radius: 5px;
            padding: 4px 8px;
            min-height: 24px;
        }
        QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
            border-color: #2563EB;
        }
        QTableWidget {
            background-color: #FFFFFF;
            alternate-background-color: #F8FAFC;
            gridline-color: #E2E8F0;
            border: 1px solid #E2E8F0;
            border-radius: 6px;
            selection-background-color: #DBEAFE;
            selection-color: #1E3A8A;
        }
        QHeaderView::section {
            background-color: #F1F5F9;
            color: #334155;
            padding: 5px 8px;
            border: none;
            border-right: 1px solid #E2E8F0;
            border-bottom: 1px solid #CBD5E1;
            font-weight: 600;
        }
        QGroupBox {
            font-weight: 600;
            color: #334155;
            border: 1px solid #E2E8F0;
            border-radius: 6px;
            margin-top: 10px;
            padding-top: 10px;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 10px;
            padding: 0 4px;
        }
        QStatusBar {
            background-color: #FFFFFF;
            border-top: 1px solid #E2E8F0;
            color: #475569;
        }
    )");
}

} // namespace

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("CampusSocialNet"));
    app.setApplicationDisplayName(QStringLiteral("校园社交网络分析与好友推荐系统"));

    QFont defaultFont(QStringLiteral("Microsoft YaHei UI"), 9);
    app.setFont(defaultFont);
    app.setStyleSheet(buildAppStyleSheet());

    MainWindow window;
    window.show();
    return app.exec();
}
