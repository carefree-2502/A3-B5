// 统一设置独立版页面样式。改变按钮外观不会改变求解策略的编号。

#pragma once

#include <QString>
#include <QWidget>

namespace b5::page_style {

inline void apply(QWidget& page) {
    page.setAttribute(Qt::WA_StyledBackground);
    page.setStyleSheet(QStringLiteral(R"(
        QWidget#b5CostInputPage, QWidget#b5ResultPage {
            background-color: #edf3ef;
        }
        QLabel {
            color: #264037;
            font-size: 13px;
        }
        QLabel[role="pageTitle"] {
            color: #142d24;
            font-size: 28px;
            font-weight: 700;
        }
        QLabel[role="sectionTitle"] {
            color: #142d24;
            font-size: 16px;
            font-weight: 700;
        }
        QLabel[role="secondary"] {
            color: #51655b;
        }
        QLabel[role="count"] {
            background-color: #e7f3ed;
            color: #245746;
            padding: 5px 10px;
            border-radius: 10px;
            font-weight: 600;
        }
        QFrame[role="panel"] {
            background-color: #ffffff;
            border: 1px solid #d7e4dc;
            border-radius: 13px;
        }
        QFrame[role="summary"] {
            background-color: #163d31;
            border: 1px solid #163d31;
            border-radius: 13px;
        }
        QFrame[role="summary"] QLabel {
            color: #d8ece1;
        }
        QFrame[role="summary"] QLabel#resultStatus {
            color: #ffffff;
            font-size: 16px;
            font-weight: 700;
        }
        QFrame[role="summary"] QLabel#minimumTotalCost {
            color: #c4f5dc;
            font-size: 40px;
            font-weight: 700;
        }
        QLabel#inputStatus {
            background-color: #fff2e8;
            border: 1px solid #f0d2bf;
            border-radius: 8px;
            color: #803d22;
            padding: 8px 12px;
        }
        QPushButton {
            background-color: #ffffff;
            border: 1px solid #cbdcd2;
            border-radius: 7px;
            color: #234b3e;
            font-size: 13px;
            font-weight: 600;
            min-height: 28px;
            padding: 3px 12px;
        }
        QPushButton:hover {
            background-color: #edf7f1;
        }
        QPushButton:pressed {
            background-color: #dceee3;
        }
        QPushButton[role="primary"] {
            background-color: #21634c;
            border-color: #21634c;
            color: #ffffff;
        }
        QPushButton[role="primary"]:hover {
            background-color: #184f3c;
        }
        QPushButton[role="primary"]:pressed {
            background-color: #123e30;
        }
        QPushButton:focus, QPushButton[role="primary"]:focus {
            border: 1px solid #408d74;
        }
        QPushButton:disabled, QPushButton[role="primary"]:disabled {
            background-color: #e9f0ec;
            border-color: #d7e4dc;
            color: #65756d;
        }
        QSpinBox, QTableWidget QLineEdit {
            background-color: #f7faf8;
            border: 1px solid #cbdcd2;
            border-radius: 6px;
            color: #142d24;
            selection-background-color: #cae7da;
            selection-color: #142d24;
            min-height: 27px;
            padding-left: 7px;
        }
        QSpinBox:focus, QTableWidget QLineEdit:focus {
            border-color: #408d74;
        }
        QSpinBox:disabled {
            color: #65756d;
        }
        QTableWidget, QPlainTextEdit {
            background-color: #ffffff;
            alternate-background-color: #f5f9f7;
            border: 1px solid #d7e4dc;
            border-radius: 7px;
            color: #142d24;
            selection-background-color: #cae7da;
            selection-color: #142d24;
            font-size: 14px;
        }
        QTableWidget {
            gridline-color: #e0e9e3;
        }
        QHeaderView, QTableCornerButton::section {
            background-color: #edf4ef;
        }
        QHeaderView::section {
            background-color: #edf4ef;
            border: 0;
            border-bottom: 1px solid #d7e4dc;
            color: #375348;
            font-size: 13px;
            font-weight: 600;
            padding: 5px 8px;
        }
        QPlainTextEdit {
            background-color: #f7faf8;
            padding: 4px 8px;
        }
    )"));
}

} // namespace b5::page_style
