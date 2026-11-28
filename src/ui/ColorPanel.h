#pragma once
#include "ui/ColorController.h"
#include "ui/Controls.h"
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <map>
namespace bc {
class ColorPanel : public QWidget {
    Q_OBJECT
  public:
    enum class PowerControl { PanelSwitch, ObsFilter };
    explicit ColorPanel(ColorController*, QWidget* parent = nullptr, PowerControl = PowerControl::PanelSwitch);

  protected:
    bool event(QEvent*) override;
    void hideEvent(QHideEvent*) override;

  private:
    void refresh();
    void refreshStatus();
    void refreshLibrary();
    void manageLooks();
    ParameterRow* addParameter(QVBoxLayout*, const std::string&);
    ColorController* controller_;
    QCheckBox* enabled_ = nullptr;
    QPushButton *undo_, *redo_, *paste_, *compare_;
    QComboBox *looks_, *lut_;
    SegmentedControl *lutSpace_, *curveChannel_, *mixerMode_;
    QLabel* status_;
    QLabel* wheelHint_;
    CurveEditor* curve_;
    QStackedWidget* curveModes_;
    int band_ = 0;
    std::map<std::string, ParameterRow*> rows_;
    std::array<QPushButton*, 7> bypass_{};
    std::array<ColorWheel*, 4> wheels_{};
    std::array<ParameterSlider*, 4> wheelLight_{};
    std::array<QLabel*, 4> wheelText_{};
    std::array<QPushButton*, 8> bands_{};
};
} // namespace bc
