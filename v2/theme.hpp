#pragma once
#include "appearance.hpp"
namespace bt {
inline QString themeStyle(){
    QString css=R"CSS(
QWidget {margin:0;font-family:"Microsoft YaHei UI";font-size:14px;color:@ink;}
QWidget#studio,QDialog#sheet {background:@base;border:1px solid @edge;border-radius:16px;}
QFrame,QLabel {background:transparent;border:0;padding:0;}
QFrame#rail {background:@rail;border-right:1px solid @line;}
QFrame#line {background:@line;border:none;}
QFrame#hint,QFrame#hero {background:@soft;border:0;border-radius:12px;}
QFrame#themeRail {background:@tile;border:1px solid @line;border-radius:11px;}
QFrame#historyIcon {background:@rail;border:1px solid @line;border-radius:11px;}
QLabel#title {font:700 21px "Segoe UI";color:@ink;}
QLabel#chip {font:600 12px "Segoe UI";border-radius:6px;background:@tile;color:@muted;}
QPushButton {padding:0;margin:0;border:0;background:transparent;min-height:39px;max-height:39px;}
QPushButton#skin {min-height:32px;max-height:32px;}
QPushButton#historyEntry {min-height:30px;max-height:30px;}
QPushButton#clearHistorySearch,QPushButton#preferenceHistory,QPushButton#whiteHelp {min-height:34px;max-height:34px;}
QPushButton#ghost,QPushButton#clear {min-height:34px;max-height:34px;}
QPushButton#tab {min-height:42px;max-height:42px;}
QPushButton#preset {min-height:75px;max-height:75px;}
QLineEdit,QComboBox,QSpinBox,QTimeEdit {
    margin:0;background:@field;border:1px solid @edge;border-radius:9px;padding:0 12px;
    color:@ink;selection-background-color:@accent;selection-color:@on;placeholder-text-color:@muted;
}
QLineEdit:hover,QComboBox:hover,QSpinBox:hover,QTimeEdit:hover {border-color:@hover;}
QLineEdit:focus,QComboBox:focus,QSpinBox:focus,QTimeEdit:focus {border-color:@accent;}
QLineEdit:disabled,QComboBox:disabled,QSpinBox:disabled,QTimeEdit:disabled {color:@muted;background:@tile;border-color:@line;}
QComboBox::drop-down {border:0;width:30px;background:none;}
QComboBox::down-arrow {image:none;width:0;height:0;}
QComboBox QAbstractItemView {background:@field;color:@ink;outline:0;border:1px solid @edge;selection-background-color:@soft;selection-color:@ink;padding:4px;}
QComboBox QAbstractItemView::item {min-height:28px;padding:4px 10px;}
QComboBox QAbstractItemView::item:selected {background:@soft;color:@accent;}
QStackedWidget,QListWidget,QListView,QAbstractScrollArea,QScrollArea {background:transparent;border:none;outline:0;padding:0;}
QListWidget::item {padding:0;background:transparent;border-radius:11px;}
QListWidget::item:hover {background:@tile;}
QListWidget::item:selected {background:transparent;border:none;}
QListWidget#picker {background:@base;color:@ink;selection-color:@accent;selection-background-color:@soft;}
QScrollBar:vertical {background:transparent;width:7px;margin:0;border:0;}
QScrollBar::handle:vertical {background:@edge;border:0;border-radius:3px;min-height:28px;}
QScrollBar::handle:vertical:hover {background:@muted;}
QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical {background:none;}
QSlider#level {background:transparent;border:0;min-height:28px;max-height:28px;padding:0;}
QSlider#level::groove:horizontal {height:5px;border:none;border-radius:2px;background:@line;}
QSlider#level::sub-page:horizontal {background:@accent;border-radius:2px;}
QSlider#level::handle:horizontal {width:14px;height:14px;margin:-6px 0px;border-radius:8px;background:@accent;border:1px solid @base;}
QSlider#level::handle:horizontal:hover,QSlider#level::handle:horizontal:focus {border:1px solid @ink;}
QSlider#level::handle:horizontal:disabled,QSlider#level::sub-page:horizontal:disabled {background:@muted;}
QToolTip {border:1px solid @edge;background:@field;color:@ink;padding:6px;}
)CSS";
    return css.replace("@ink",fore()).replace("@muted",minor()).replace("@accent",sea()).replace("@on",pick("#FFFFFF","#0E3029"))
        .replace("@edge",pick("#C7D4DD","#394657")).replace("@line",lineColor()).replace("@hover",pick("#849CAB","#586B80"))
        .replace("@base",canvas()).replace("@rail",pick("#F0F5F7","#0F151E")).replace("@soft",pick("#E6F4F1","#1A2C35"))
        .replace("@tile",pick("#E7EFF2","#202A39")).replace("@field",pick("#FFFFFF","#0F151F"));
}
}
