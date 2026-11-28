#pragma once
#include "core/Parameters.h"
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QToolButton>
#include <QWidget>
#include <functional>
namespace bc {
class SegmentedControl : public QWidget {
    Q_OBJECT
  public:
    explicit SegmentedControl(QWidget* parent = nullptr);
    void addItems(const QStringList&);
    int currentIndex() const {
        return current_;
    }
    void setCurrentIndex(int);
  signals:
    void currentIndexChanged(int);
    void activated(int);

  private:
    QHBoxLayout* box_;
    QButtonGroup* group_;
    int current_ = -1;
};
class NumberEdit : public QLineEdit {
  public:
    void beginEdit();
    void cancelEdit() {
        finish(false);
    }
    explicit NumberEdit(QWidget* parent = nullptr);
    void display(double value, int decimals, bool plus = false);
    std::function<void(double)> edited;
    double minimum = -100, maximum = 100;
    int inputDecimals = 0;

  protected:
    bool event(QEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void focusOutEvent(QFocusEvent*) override;

  private:
    void finish(bool);
    bool editing_ = false;
    double value_ = 0;
    int decimals_ = 0;
    bool plus_ = false;
};
class ParameterSlider : public QWidget {
  public:
    explicit ParameterSlider(const Parameter&, QWidget* parent = nullptr);
    void cancelInteraction();
    void setResetAvailable(bool enabled) {
        reset_->setVisible(enabled);
    }
    void setAmount(float);
    float amount() const {
        return value_;
    }
    std::function<void(float)> edited;
    std::function<void()> requestEditor;
    void setColors(QColor left, QColor right) {
        left_ = left;
        right_ = right;
    }

  protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void wheelEvent(QWheelEvent*) override;

  private:
    void dragAt(float);
    void commit();
    Parameter spec_;
    float value_ = 0, pending_ = 0, beforePress_ = 0;
    bool dragging_ = false;
    QTimer timer_;
    QToolButton* reset_;
    QColor left_, right_;
};
class ParameterRow : public QWidget {
  public:
    explicit ParameterRow(const Parameter&, QWidget* parent = nullptr);
    ~ParameterRow() override;
    void setAmount(float);
    std::function<void(float)> edited;
    ParameterSlider* slider;
    NumberEdit* number;

  private:
    Parameter spec_;
};
class CurveEditor : public QWidget {
  public:
    explicit CurveEditor(QWidget* parent = nullptr);
    void setCurve(const veyra::engine::ColorCurve& c, int channel);
    void cancelInteraction();
    std::function<void(const std::vector<veyra::engine::ColorCurvePoint>&)> edited;

  protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    QSize sizeHint() const override {
        return {320, 240};
    }

  private:
    QRectF graph() const;
    int nearest(QPointF) const;
    void movePoint(QPointF);
    void send();
    std::vector<veyra::engine::ColorCurvePoint> points_, model_;
    int channel_ = 0, active_ = -1;
    bool draft_ = false;
    QTimer sendTimer_, releaseTimer_;
};
class ColorWheel : public QWidget {
  public:
    void cancelInteraction() {
        dragging_ = false;
    }
    explicit ColorWheel(QWidget* parent = nullptr);
    void setWheel(const veyra::engine::ColorGradingWheel&);
    std::function<void(float, float, float)> edited;

  protected:
    void paintEvent(QPaintEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override {
        dragging_ = false;
    }

  private:
    void pick(QPointF);
    veyra::engine::ColorGradingWheel value_;
    bool dragging_ = false;
};
} // namespace bc
