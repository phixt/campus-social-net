#include "MainWindow.h"

#include <QApplication>
#include <QColor>
#include <QFont>
#include <QPalette>
#include <QStyleFactory>

namespace {

QPalette buildLightPalette() {
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(QStringLiteral("#F4F6FA")));
    pal.setColor(QPalette::WindowText, QColor(QStringLiteral("#1E293B")));
    pal.setColor(QPalette::Base, QColor(QStringLiteral("#FFFFFF")));
    pal.setColor(QPalette::AlternateBase, QColor(QStringLiteral("#F8FAFC")));
    pal.setColor(QPalette::ToolTipBase, QColor(QStringLiteral("#FFFFFF")));
    pal.setColor(QPalette::ToolTipText, QColor(QStringLiteral("#0F172A")));
    pal.setColor(QPalette::Text, QColor(QStringLiteral("#0F172A")));
    pal.setColor(QPalette::PlaceholderText, QColor(QStringLiteral("#94A3B8")));
    pal.setColor(QPalette::Button, QColor(QStringLiteral("#FFFFFF")));
    pal.setColor(QPalette::ButtonText, QColor(QStringLiteral("#1E293B")));
    pal.setColor(QPalette::BrightText, QColor(QStringLiteral("#FFFFFF")));
    pal.setColor(QPalette::Highlight, QColor(QStringLiteral("#2563EB")));
    pal.setColor(QPalette::HighlightedText, QColor(QStringLiteral("#FFFFFF")));
    pal.setColor(QPalette::Link, QColor(QStringLiteral("#2563EB")));

    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(QStringLiteral("#94A3B8")));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(QStringLiteral("#94A3B8")));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor(QStringLiteral("#94A3B8")));
    return pal;
}

QString buildAppStyleSheet() {
    return QStringLiteral(R"(
        QWidget {
            color: #1E293B;
        }
        QMainWindow, QDialog {
            background-color: #F4F6FA;
            color: #1E293B;
        }
        QMenuBar {
            background-color: #FFFFFF;
            color: #1E293B;
            border-bottom: 1px solid #E2E8F0;
            padding: 2px 6px;
        }
        QMenuBar::item {
            background-color: transparent;
            color: #1E293B;
            padding: 4px 10px;
            border-radius: 4px;
        }
        QMenuBar::item:selected {
            background-color: #EFF6FF;
            color: #1D4ED8;
        }
        QMenu {
            background-color: #FFFFFF;
            color: #1E293B;
            border: 1px solid #CBD5E1;
            padding: 4px;
        }
        QMenu::item {
            padding: 6px 20px 6px 12px;
            border-radius: 4px;
            color: #1E293B;
        }
        QMenu::item:selected {
            background-color: #EFF6FF;
            color: #1D4ED8;
        }
        QMenu::separator {
            height: 1px;
            background: #E2E8F0;
            margin: 4px 6px;
        }
        QToolTip {
            background-color: #FFFFFF;
            color: #0F172A;
            border: 1px solid #CBD5E1;
            padding: 6px 8px;
        }
        QToolBar#mainToolBar {
            background-color: #FFFFFF;
            border-bottom: 1px solid #E2E8F0;
            padding: 6px 10px;
            spacing: 6px;
        }
        QLabel {
            color: #1E293B;
            background-color: transparent;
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
        QLabel#zoomBadge {
            background-color: #F1F5F9;
            color: #334155;
            border: 1px solid #E2E8F0;
            border-radius: 4px;
            padding: 2px 6px;
            min-width: 44px;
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
        QCheckBox {
            color: #1E293B;
            spacing: 6px;
            background-color: transparent;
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
        QPushButton[compact="true"] {
            padding: 2px 0px;
            min-width: 28px;
            max-width: 28px;
            min-height: 24px;
            font-weight: 700;
            font-size: 13px;
        }
        QPushButton[variant="primary"] {
            background-color: #2563EB;
            color: #FFFFFF;
            border: 1px solid #1D4ED8;
        }
        QPushButton[variant="primary"]:hover {
            background-color: #1D4ED8;
        }
        QPushButton[variant="primary"]:disabled {
            background-color: #93C5FD;
            color: #FFFFFF;
            border-color: #93C5FD;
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
        QTabWidget::pane {
            background-color: #FFFFFF;
            border: 1px solid #E2E8F0;
            border-radius: 8px;
            top: -1px;
        }
        QTabWidget > QWidget {
            background-color: #FFFFFF;
        }
        QTabBar::tab {
            background-color: #E2E8F0;
            color: #475569;
            padding: 7px 14px;
            margin-right: 4px;
            border-top-left-radius: 6px;
            border-top-right-radius: 6px;
            font-weight: 600;
        }
        QTabBar::tab:hover {
            background-color: #CBD5E1;
            color: #1E293B;
        }
        QTabBar::tab:selected {
            background-color: #FFFFFF;
            color: #1D4ED8;
            border: 1px solid #E2E8F0;
            border-bottom: 2px solid #2563EB;
        }
        QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QTextEdit {
            background-color: #FFFFFF;
            color: #0F172A;
            border: 1px solid #CBD5E1;
            border-radius: 5px;
            padding: 4px 8px;
            selection-background-color: #DBEAFE;
            selection-color: #1E3A8A;
        }
        QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
            min-height: 24px;
        }
        QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus, QTextEdit:focus {
            border-color: #2563EB;
        }
        QComboBox::drop-down {
            border: none;
            width: 22px;
        }
        QComboBox QAbstractItemView {
            background-color: #FFFFFF;
            color: #0F172A;
            border: 1px solid #CBD5E1;
            selection-background-color: #DBEAFE;
            selection-color: #1E3A8A;
            outline: 0;
        }
        QTableWidget, QTableView {
            background-color: #FFFFFF;
            alternate-background-color: #F8FAFC;
            color: #0F172A;
            gridline-color: #E2E8F0;
            border: 1px solid #E2E8F0;
            border-radius: 6px;
            selection-background-color: #DBEAFE;
            selection-color: #1E3A8A;
            outline: 0;
        }
        QTableWidget::item, QTableView::item {
            color: #0F172A;
            padding: 3px 6px;
        }
        QTableWidget::item:selected, QTableView::item:selected {
            background-color: #DBEAFE;
            color: #1E3A8A;
        }
        QHeaderView::section {
            background-color: #F1F5F9;
            color: #334155;
            padding: 6px 8px;
            border: none;
            border-right: 1px solid #E2E8F0;
            border-bottom: 1px solid #CBD5E1;
            font-weight: 600;
        }
        QProgressBar {
            border: 1px solid #CBD5E1;
            border-radius: 4px;
            background-color: #F1F5F9;
            color: #0F172A;
            text-align: center;
            min-height: 18px;
        }
        QProgressBar::chunk {
            background-color: #3B82F6;
            border-radius: 3px;
        }
        QGroupBox {
            font-weight: 600;
            color: #334155;
            background-color: #FFFFFF;
            border: 1px solid #E2E8F0;
            border-radius: 6px;
            margin-top: 10px;
            padding-top: 10px;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 10px;
            padding: 0 4px;
            background-color: #FFFFFF;
        }
        QStatusBar {
            background-color: #FFFFFF;
            border-top: 1px solid #E2E8F0;
            color: #475569;
        }
        QStatusBar QLabel {
            color: #475569;
            padding: 0 6px;
        }
        QScrollBar:vertical {
            background: #F8FAFC;
            width: 10px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: #CBD5E1;
            min-height: 24px;
            border-radius: 5px;
        }
        QScrollBar::handle:vertical:hover {
            background: #94A3B8;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0;
        }
        QScrollBar:horizontal {
            background: #F8FAFC;
            height: 10px;
            margin: 0;
        }
        QScrollBar::handle:horizontal {
            background: #CBD5E1;
            min-width: 24px;
            border-radius: 5px;
        }
        QScrollBar::handle:horizontal:hover {
            background: #94A3B8;
        }
        QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
            width: 0;
        }
    )");
}

} // namespace

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("CampusSocialNet"));
    app.setApplicationDisplayName(QStringLiteral("校园社交网络分析与好友推荐系统"));

    // 锁定 Fusion 风格 + 完整亮色 QPalette，彻底避免 Windows 深色模式导致白底白字/黑面板
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    app.setPalette(buildLightPalette());

    QFont defaultFont(QStringLiteral("Microsoft YaHei UI"), 9);
    defaultFont.setStyleStrategy(QFont::PreferAntialias);
    app.setFont(defaultFont);
    app.setStyleSheet(buildAppStyleSheet());

    MainWindow window;
    window.show();
    return app.exec();
}
