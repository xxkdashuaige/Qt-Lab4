#ifndef CHATUI_H
#define CHATUI_H

#include <QWidget>

namespace ChatUi {
inline void apply(QWidget &window)
{
    window.setStyleSheet(QStringLiteral(R"(
        QMainWindow, QWidget#chatSurface { background: #f4f7fa; color: #14283e; }
        QLabel { color: #314961; }
        QLabel#title { color: #14283e; font-size: 24px; font-weight: 700; }
        QLabel#status { color: #176458; font-weight: 600; }
        QGroupBox { border: 1px solid #c7d4df; border-radius: 7px;
                    margin-top: 12px; padding-top: 5px; font-weight: 600; }
        QGroupBox::title { subcontrol-origin: margin; left: 9px; padding: 0 4px; }
        QLineEdit, QSpinBox, QComboBox, QPlainTextEdit, QListWidget {
            background: white; color: #182f46; border: 1px solid #b9cad9;
            border-radius: 5px; padding: 5px; selection-background-color: #226c9a;
        }
        QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border-color: #226c9a; }
        QLineEdit:disabled, QSpinBox:disabled, QComboBox:disabled {
            background: #eaf0f5; color: #566879;
        }
        QPushButton { background: #ffffff; color: #194b6a; border: 1px solid #9eb6ca;
                      border-radius: 5px; padding: 6px 13px; min-height: 19px; }
        QPushButton:hover { background: #e7f1f7; }
        QPushButton:focus { border-color: #226c9a; }
        QPushButton[primary="true"] { background: #185778; color: white; border-color: #185778; }
        QPushButton[primary="true"]:hover { background: #226c90; }
        QPushButton:disabled { background: #e8edf2; color: #64768a; border-color: #c7d4df; }
    )"));
}
}

#endif
