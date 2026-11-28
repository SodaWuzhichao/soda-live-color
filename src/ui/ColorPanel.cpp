#include "ui/ColorPanel.h"
#include <QApplication>
#include <QButtonGroup>
#include <QDialog>
#include <QEvent>
#include <QFileDialog>
#include <QGridLayout>
#include <QHideEvent>
#include <QInputDialog>
#include <QListWidget>
#include <QMessageBox>
#include <QPointer>
#include <QScrollArea>
#include <QSignalBlocker>
#include <algorithm>
namespace bc {
namespace {
QPushButton* button(const QString& text, QBoxLayout* layout, const char* name) {
    auto* b = new QPushButton(text);
    b->setObjectName(name);
    b->setMinimumHeight(28);
    layout->addWidget(b);
    return b;
}
} // namespace
ColorPanel::ColorPanel(ColorController* c, QWidget* parent, PowerControl power)
    : QWidget(parent), controller_(c) {
    setObjectName("color-panel");
    // Keep compact Veyra controls usable under the original dock's global padding/min-width rules.
    setStyleSheet("QPushButton { min-width:0px; padding:0px 4px; }"
                  "QLineEdit { padding:0px 2px; }"
                  "QPushButton[colourFold=\"true\"] { text-align:left; border:0; background:transparent; }"
                  "QPushButton[colourFold=\"true\"]:checked { background:transparent; }");
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    outer->addWidget(scroll);
    auto* content = new QWidget;
    content->setMinimumWidth(320);
    auto* root = new QVBoxLayout(content);
    root->setContentsMargins(10, 8, 10, 8);
    root->setSpacing(6);
    scroll->setWidget(content);
    auto* top = new QHBoxLayout;
    auto* title = new QLabel(tr("调色"));
    top->addWidget(title);
    top->addStretch();
    if (power == PowerControl::PanelSwitch) {
        enabled_ = new QCheckBox(tr("启用调色"));
        enabled_->setObjectName("colour-master");
        top->addWidget(enabled_);
        connect(enabled_, &QCheckBox::toggled, c, &ColorController::setEnabled);
    }
    root->addLayout(top);
    auto* tools = new QHBoxLayout;
    tools->setSpacing(2);
    undo_ = button("↶", tools, "colour-undo");
    undo_->setToolTip(tr("撤销"));
    redo_ = button("↷", tools, "colour-redo");
    redo_->setToolTip(tr("重做"));
    auto* copy = button(tr("复制"), tools, "colour-copy");
    paste_ = button(tr("粘贴"), tools, "colour-paste");
    tools->addStretch();
    compare_ = button(tr("查看调色前"), tools, "colour-original-hold");
    auto* reset = button(tr("还原"), tools, "colour-reset-all");
    root->addLayout(tools);
    connect(undo_, &QPushButton::clicked, c, &ColorController::undo);
    connect(redo_, &QPushButton::clicked, c, &ColorController::redo);
    connect(copy, &QPushButton::clicked, c, &ColorController::copy);
    connect(paste_, &QPushButton::clicked, c, &ColorController::paste);
    connect(reset, &QPushButton::clicked, this, [c] { c->reset(-1); });
    compare_->setToolTip(tr("按住暂时旁路调色，松开恢复。预览、直播和录制都会使用当前画面。"));
    connect(compare_, &QPushButton::pressed, this, [c] { c->setCompared(true); });
    connect(compare_, &QPushButton::released, this, [c] { c->setCompared(false); });
    connect(qApp, &QApplication::applicationStateChanged, this, [c](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive)
            c->setCompared(false);
    });
    auto* presetBar = new QHBoxLayout;
    looks_ = new QComboBox;
    looks_->setObjectName("colour-look-select");
    presetBar->addWidget(looks_, 1);
    auto* save = button(tr("保存"), presetBar, "colour-look-save");
    auto* manage = button(tr("管理"), presetBar, "colour-look-manage");
    root->addLayout(presetBar);
    connect(looks_, &QComboBox::activated, this, [this](int index) {
        if (index > 0)
            controller_->useLook(index - 1);
    });
    connect(save, &QPushButton::clicked, this, [this] {
        QPointer<ColorPanel> guard(this);
        const auto context = controller_->contextIdentity();
        const auto snapshot = controller_->settings();
        bool ok = false;
        auto name = QInputDialog::getText(this, tr("保存调色预设"), tr("名称（最多48字符）"),
                                          QLineEdit::Normal, {}, &ok);
        if (!guard || context != controller_->contextIdentity() || snapshot != controller_->settings())
            return;
        if (ok) {
            bool replace = controller_->lookNames().contains(name);
            if (replace && QMessageBox::question(this, tr("覆盖预设"), tr("覆盖“%1”的参数？").arg(name)) !=
                               QMessageBox::Yes)
                return;
            if (!guard || context != controller_->contextIdentity() || snapshot != controller_->settings())
                return;
            controller_->saveLook(name, replace);
        }
    });
    connect(manage, &QPushButton::clicked, this, &ColorPanel::manageLooks);
    status_ = new QLabel;
    status_->setWordWrap(true);
    status_->setObjectName("colour-status");
    root->addWidget(status_);
    connect(c, &ColorController::runtimeStatusChanged, this, &ColorPanel::refreshStatus);
    connect(c, &ColorController::error, this, [this](const QString& e) {
        status_->setText(e);
        status_->setStyleSheet("color:#ffb547");
    });
    const QStringList titles{tr("亮"),       tr("颜色"), tr("曲线"), tr("混色器"),
                             tr("颜色分级"), tr("校准"), "LUT",      tr("效果")};
    for (int group = 0; group < 8; ++group) {
        auto* card = new QFrame;
        card->setObjectName("colour-section-" + QString::number(group));
        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(10, 4, 10, 8);
        cardLayout->setSpacing(0);
        auto* header = new QHBoxLayout;
        auto* fold = new QPushButton((group < 2 ? "▾ " : "▸ ") + titles[group]);
        fold->setCheckable(true);
        fold->setProperty("colourFold", true);
        fold->setChecked(group < 2);
        fold->setFlat(true);
        fold->setObjectName("colour-fold-" + QString::number(group));
        header->addWidget(fold, 1);
        if (group < 7) {
            auto* eye = button("◉", header, ("colour-bypass-" + std::to_string(group)).c_str());
            eye->setFixedSize(24, 24);
            bypass_[group] = eye;
            connect(eye, &QPushButton::clicked, this, [this, group] {
                auto s = controller_->settings();
                s.groupBypassMask ^= 1u << group;
                controller_->change(s);
            });
        }
        auto* restore = button("↺", header, ("colour-reset-" + std::to_string(group)).c_str());
        restore->setFixedSize(26, 26);
        restore->setToolTip(tr("还原此组"));
        connect(restore, &QPushButton::clicked, this, [c, group] { c->reset(group); });
        cardLayout->addLayout(header);
        auto* body = new QWidget;
        auto* box = new QVBoxLayout(body);
        box->setContentsMargins(0, 4, 0, 0);
        box->setSpacing(0);
        cardLayout->addWidget(body);
        body->setVisible(group < 2);
        connect(fold, &QPushButton::toggled, this, [body, fold, t = titles[group]](bool open) {
            body->setVisible(open);
            fold->setText((open ? "▾ " : "▸ ") + t);
        });
        root->addWidget(card);
        if (group == 0 || group == 1 || group == 5 || group == 7) {
            for (const auto& p : parameters())
                if (p.group == group)
                    addParameter(box, p.key);
            if (group == 1) {
                auto* note = new QLabel(tr("色温为相对值；采集卡没有拍摄白平衡。"));
                note->setWordWrap(true);
                box->addWidget(note);
            }
        }
        if (group == 2) {
            auto* modes = new SegmentedControl;
            modes->setObjectName("colour-curve-mode");
            modes->addItems({tr("点曲线"), tr("参数曲线")});
            box->addWidget(modes);
            curveModes_ = new QStackedWidget;
            box->addWidget(curveModes_);
            auto* pointsPage = new QWidget;
            auto* pl = new QVBoxLayout(pointsPage);
            pl->setContentsMargins(0, 4, 0, 0);
            curveChannel_ = new SegmentedControl;
            curveChannel_->setObjectName("colour-curve-channels");
            curveChannel_->addItems({"RGB", tr("红"), tr("绿"), tr("蓝")});
            pl->addWidget(curveChannel_);
            curve_ = new CurveEditor;
            curve_->setObjectName("colour-curve-canvas");
            pl->addWidget(curve_);
            auto* note = new QLabel(tr("单击加点并拖动 · 右键删点 · 最多8点"));
            pl->addWidget(note);
            auto* resetChannel = new QPushButton(tr("还原通道"));
            pl->addWidget(resetChannel);
            curveModes_->addWidget(pointsPage);
            auto* paramPage = new QWidget;
            auto* pal = new QVBoxLayout(paramPage);
            pal->setContentsMargins(0, 0, 0, 0);
            pal->setSpacing(0);
            for (const auto& p : parameters())
                if (p.group == 2)
                    addParameter(pal, p.key);
            curveModes_->addWidget(paramPage);
            connect(modes, &SegmentedControl::currentIndexChanged, curveModes_,
                    &QStackedWidget::setCurrentIndex);
            connect(curveChannel_, &SegmentedControl::currentIndexChanged, this, [this] { refresh(); });
            curve_->edited = [this](const auto& points) {
                auto s = controller_->settings();
                if (setCurve(s, curveChannel_->currentIndex(), points))
                    controller_->change(s, true);
            };
            connect(resetChannel, &QPushButton::clicked, this, [this] {
                auto s = controller_->settings();
                s.curves[curveChannel_->currentIndex()].reset();
                controller_->change(s);
            });
        }
        if (group == 3) {
            mixerMode_ = new SegmentedControl;
            mixerMode_->setObjectName("colour-mixer-mode");
            mixerMode_->addItems({"HSL", tr("黑白")});
            auto* modeRow = new QHBoxLayout;
            modeRow->addWidget(new QLabel(tr("模式")), 1);
            modeRow->addWidget(mixerMode_);
            box->addLayout(modeRow);
            auto* bands = new QHBoxLayout;
            bands->setSpacing(6);
            QStringList colors{"#ff5a5a", "#ff9a3d", "#f5d547", "#4cd964",
                               "#3dd6c8", "#4f8bff", "#9b6bff", "#ff5ac8"};
            for (int i = 0; i < 8; ++i) {
                auto* b = new QPushButton;
                b->setFixedHeight(22);
                b->setMinimumWidth(10);
                b->setObjectName("colour-mixer-band-" + QString::number(i));
                b->setProperty("bandColor", colors[i]);
                b->setStyleSheet("background:" + colors[i] + ";border-radius:6px;");
                bands->addWidget(b);
                bands_[i] = b;
                connect(b, &QPushButton::clicked, this, [this, i] {
                    band_ = i;
                    refresh();
                });
            }
            box->addLayout(bands);
            for (const auto& p : parameters())
                if (p.group == 3)
                    addParameter(box, p.key);
            connect(mixerMode_, &SegmentedControl::currentIndexChanged, this, [this](int m) {
                auto s = controller_->settings();
                s.blackWhite = m == 1;
                controller_->change(s);
            });
        }
        if (group == 4) {
            auto* grid = new QGridLayout;
            grid->setHorizontalSpacing(14);
            grid->setVerticalSpacing(14);
            QStringList zones{tr("阴影"), tr("中间调"), tr("高光"), tr("全局")};
            for (int z = 0; z < 4; ++z) {
                auto* zone = new QWidget;
                auto* zl = new QVBoxLayout(zone);
                zl->setContentsMargins(0, 0, 0, 0);
                zl->setSpacing(6);
                auto* label = new QLabel(zones[z]);
                label->setAlignment(Qt::AlignCenter);
                zl->addWidget(label);
                wheels_[z] = new ColorWheel;
                wheels_[z]->setObjectName("colour-wheel-" + QString::number(z));
                zl->addWidget(wheels_[z], 0, Qt::AlignHCenter);
                wheelLight_[z] =
                    new ParameterSlider(*parameter("grading." + std::to_string(z) + ".luminance"));
                zl->addWidget(wheelLight_[z], 0, Qt::AlignHCenter);
                wheelText_[z] = new QLabel;
                wheelText_[z]->setAlignment(Qt::AlignCenter);
                zl->addWidget(wheelText_[z]);
                grid->addWidget(zone, z / 2, z % 2);
                wheels_[z]->edited = [this, z](float h, float sat, float l) {
                    auto s = controller_->settings();
                    s.grading[z] = {h, sat, l};
                    controller_->change(s, true);
                };
                wheelLight_[z]->edited = [this, z](float l) {
                    controller_->setParameter("grading." + QString::number(z) + ".luminance", std::round(l));
                };
            }
            box->addLayout(grid);
            addParameter(box, "gradingBlending")->setToolTip(tr("控制阴影、中间调和高光色轮的过渡与重叠。"));
            addParameter(box, "gradingBalance")->setToolTip(tr("负值扩大阴影色轮影响，正值扩大高光色轮影响。"));
            wheelHint_ = new QLabel(tr("先调整阴影、中间调或高光色轮，再调混合和平衡。"));
            wheelHint_->setWordWrap(true);
            box->addWidget(wheelHint_);
        }
        if (group == 6) {
            auto* fileRow = new QHBoxLayout;
            fileRow->addWidget(new QLabel(tr("LUT文件")), 1);
            lut_ = new QComboBox;
            lut_->setObjectName("colour-lut-select");
            lut_->setMinimumWidth(170);
            fileRow->addWidget(lut_);
            box->addLayout(fileRow);
            auto* import = new QPushButton(tr("导入 LUT…"));
            import->setObjectName("colour-lut-import");
            box->addWidget(import, 0, Qt::AlignLeft);
            addParameter(box, "lutStrength");
            lutSpace_ = new SegmentedControl;
            lutSpace_->addItems({"Cineon", "sRGB", "PQ"});
            lutSpace_->setObjectName("colour-lut-input-space");
            box->addWidget(lutSpace_);
            auto* note = new QLabel(tr("LUT保存在OBS用户配置目录。输入域不代表HDR输出支持。"));
            note->setWordWrap(true);
            box->addWidget(note);
            connect(import, &QPushButton::clicked, this, [this] {
                QPointer<ColorPanel> guard(this);
                const auto context = controller_->contextIdentity();
                auto path = QFileDialog::getOpenFileName(this, tr("导入 LUT"), {}, tr("LUT 文件 (*.cube *.png)"));
                if (guard && context == controller_->contextIdentity() && !path.isEmpty())
                    controller_->importLut(path);
            });
            connect(lut_, &QComboBox::activated, this,
                    [this](int i) { controller_->selectLut(lut_->itemData(i).toString()); });
            connect(lutSpace_, &SegmentedControl::activated, this, [this](int i) {
                auto s = controller_->settings();
                s.lutInputSpace = i;
                controller_->change(s);
            });
        }
    }
    root->addStretch();
    connect(c, &ColorController::contextChanged, this, [this] {
        for (auto& [key, row] : rows_) {
            row->slider->cancelInteraction();
            row->number->cancelEdit();
        }
        curve_->cancelInteraction();
        for (auto* w : wheels_)
            w->cancelInteraction();
        for (auto* slider : wheelLight_)
            slider->cancelInteraction();
    });
    connect(c, &ColorController::changed, this, &ColorPanel::refresh);
    connect(c, &ColorController::libraryChanged, this, &ColorPanel::refreshLibrary);
    refreshLibrary();
    refresh();
}
ParameterRow* ColorPanel::addParameter(QVBoxLayout* box, const std::string& key) {
    auto* row = new ParameterRow(*parameter(key));
    box->addWidget(row);
    rows_[key] = row;
    row->edited = [this, key](float v) { controller_->setParameter(QString::fromStdString(key), v); };
    return row;
}
void ColorPanel::refresh() {
    const auto& s = controller_->settings();
    QSignalBlocker b(mixerMode_), d(lutSpace_);
    if (enabled_) {
        const QSignalBlocker a(enabled_);
        enabled_->setChecked(s.enabled);
        enabled_->setEnabled(controller_->available());
    }
    mixerMode_->setCurrentIndex(s.blackWhite ? 1 : 0);
    lutSpace_->setCurrentIndex(s.lutInputSpace);
    undo_->setEnabled(controller_->available() && controller_->document().canUndo());
    redo_->setEnabled(controller_->available() && controller_->document().canRedo());
    paste_->setEnabled(controller_->available() && controller_->hasCopy());
    compare_->setEnabled(controller_->available());
    for (auto& [key, row] : rows_) {
        row->setAmount(value(s, key));
        row->setEnabled(controller_->available());
        if (key.starts_with("mixer") || key.starts_with("blackWhiteMix")) {
            auto pos = key.find('.');
            bool bw = key.starts_with("blackWhiteMix");
            row->setVisible(int(key[pos + 1] - '0') == band_ && bw == s.blackWhite);
        }
    }
    const bool regionalWheels = std::any_of(s.grading.begin(), s.grading.begin() + 3, [](const auto& wheel) {
        return wheel.saturation != 0 || wheel.luminance != 0;
    });
    const bool gradingAvailable = controller_->available() && (s.groupBypassMask & (1u << 4)) == 0;
    rows_.at("gradingBlending")->setEnabled(gradingAvailable && regionalWheels);
    rows_.at("gradingBalance")->setEnabled(gradingAvailable && regionalWheels);
    wheelHint_->setVisible(gradingAvailable && !regionalWheels);
    for (int i = 0; i < 7; ++i) {
        bool off = (s.groupBypassMask & (1u << i)) != 0;
        bypass_[i]->setText(off ? "◌" : "◉");
        bypass_[i]->setToolTip(off ? tr("恢复此组") : tr("旁路此组"));
    }
    for (int i = 0; i < 8; ++i) {
        bool selected = i == band_;
        if (!bands_[i]->property("selected").isValid() ||
            bands_[i]->property("selected").toBool() != selected) {
            bands_[i]->setProperty("selected", selected);
            bands_[i]->setStyleSheet("background:" + bands_[i]->property("bandColor").toString() +
                                     ";border-radius:7px;border:2px solid " +
                                     (selected ? "#ffffff" : "transparent") + ";");
        }
    }
    curve_->setCurve(s.curves[curveChannel_->currentIndex()], curveChannel_->currentIndex());
    for (int z = 0; z < 4; ++z) {
        wheels_[z]->setWheel(s.grading[z]);
        wheelLight_[z]->setAmount(s.grading[z].luminance);
        wheelText_[z]->setText(QString("H %1° · S %2 · L %3")
                                   .arg(qRound(s.grading[z].hue))
                                   .arg(qRound(s.grading[z].saturation))
                                   .arg(qRound(s.grading[z].luminance)));
    }
    QString name = QString::fromStdWString(s.lutNameString());
    int idx = lut_->findData(name);
    if (idx < 0 && !name.isEmpty()) {
        lut_->addItem(tr("缺失：%1").arg(name), name);
        idx = lut_->count() - 1;
    }
    QSignalBlocker l(lut_);
    lut_->setCurrentIndex(std::max(0, idx));
    refreshStatus();
}
void ColorPanel::refreshStatus() {
    const auto& s = controller_->settings();
    const auto name = QString::fromStdWString(s.lutNameString());
    if (!controller_->available())
        status_->setText(tr("请选择一个输入源并添加调色滤镜"));
    else if (!name.isEmpty() && !controller_->selectedLut())
        status_->setText(tr("LUT资源缺失或损坏：%1；画面暂不使用此LUT").arg(name));
    else
        status_->setText(controller_->runtimeStatus());
    status_->setVisible(!status_->text().isEmpty());
}
void ColorPanel::refreshLibrary() {
    QSignalBlocker a(looks_), b(lut_);
    QString selected = lut_->currentData().toString();
    looks_->clear();
    looks_->addItem(tr("选择预设…"));
    looks_->addItems(controller_->lookNames());
    lut_->clear();
    lut_->addItem(tr("不使用LUT"), QString());
    for (const auto& name : controller_->lutNames())
        lut_->addItem(name, name);
    int i = lut_->findData(selected);
    lut_->setCurrentIndex(std::max(0, i));
}
void ColorPanel::manageLooks() {
    QPointer<ColorPanel> self(this);
    QPointer<QDialog> dlg(new QDialog(this));
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowModality(Qt::WindowModal);
    dlg->setWindowTitle(tr("调色预设"));
    auto* box = new QVBoxLayout(dlg);
    auto* list = new QListWidget;
    list->addItems(controller_->lookNames());
    box->addWidget(list);
    auto* tools = new QHBoxLayout;
    auto* import = button(tr("导入…"), tools, "look-import");
    auto* exportButton = button(tr("导出…"), tools, "look-export");
    auto* remove = button(tr("删除"), tools, "look-delete");
    auto* close = button(tr("关闭"), tools, "look-close");
    box->addLayout(tools);
    auto refreshList = [self, list = QPointer<QListWidget>(list)] {
        if (!self || !list)
            return;
        list->clear();
        list->addItems(self->controller_->lookNames());
    };
    connect(import, &QPushButton::clicked, dlg, [self, dlg, refreshList] {
        auto path = QFileDialog::getOpenFileName(dlg, tr("导入预设"), {}, "Veyra color (*.vpcolor)");
        if (self && dlg && !path.isEmpty()) {
            self->controller_->importLook(path);
            refreshList();
        }
    });
    connect(exportButton, &QPushButton::clicked, dlg, [self, list, dlg] {
        if (list->currentRow() < 0)
            return;
        const auto name = list->currentItem()->text();
        auto path =
            QFileDialog::getSaveFileName(dlg, tr("导出预设"), name + ".vpcolor", "Veyra color (*.vpcolor)");
        if (self && dlg && !path.isEmpty())
            self->controller_->exportLook(self->controller_->lookNames().indexOf(name), path);
    });
    connect(remove, &QPushButton::clicked, dlg, [self, list, refreshList] {
        if (list->currentRow() >= 0) {
            self->controller_->deleteLook(list->currentRow());
            refreshList();
        }
    });
    connect(controller_, &ColorController::libraryChanged, dlg, refreshList);
    connect(close, &QPushButton::clicked, dlg, &QDialog::accept);
    dlg->resize(400, 300);
    dlg->open();
}
bool ColorPanel::event(QEvent* e) {
    if (e->type() == QEvent::WindowDeactivate)
        controller_->setCompared(false);
    return QWidget::event(e);
}
void ColorPanel::hideEvent(QHideEvent* e) {
    controller_->setCompared(false);
    QWidget::hideEvent(e);
}
} // namespace bc
