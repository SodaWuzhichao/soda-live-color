#include "ui/Controls.h"
#include <QFocusEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QSignalBlocker>
#include <QWheelEvent>
#include <algorithm>
#include <numbers>
namespace bc {
SegmentedControl::SegmentedControl(QWidget* parent) : QWidget(parent) {
    box_ = new QHBoxLayout(this);
    box_->setContentsMargins(0, 0, 0, 0);
    box_->setSpacing(0);
    group_ = new QButtonGroup(this);
    group_->setExclusive(true);
    connect(group_, &QButtonGroup::idClicked, this, [this](int i) {
        setCurrentIndex(i);
        emit activated(i);
    });
}
void SegmentedControl::addItems(const QStringList& names) {
    for (const auto& name : names) {
        int i = group_->buttons().size();
        auto* b = new QPushButton(name);
        b->setCheckable(true);
        b->setMinimumHeight(28);
        group_->addButton(b, i);
        box_->addWidget(b, 1);
    }
    if (current_ < 0 && group_->button(0))
        setCurrentIndex(0);
}
void SegmentedControl::setCurrentIndex(int i) {
    if (i == current_ || !group_->button(i))
        return;
    current_ = i;
    group_->button(i)->setChecked(true);
    emit currentIndexChanged(i);
}

NumberEdit::NumberEdit(QWidget* p) : QLineEdit(p) {
    setReadOnly(true);
    setFrame(false);
    setAlignment(Qt::AlignRight);
    setCursor(Qt::IBeamCursor);
    setMaximumWidth(40);
    setMinimumWidth(40);
    setToolTip(tr("单击输入，Enter或失焦应用，Esc取消"));
    connect(this, &QLineEdit::editingFinished, this, [this] { finish(true); });
}
void NumberEdit::display(double v, int d, bool plus) {
    value_ = v;
    decimals_ = d;
    plus_ = plus;
    if (!editing_)
        setText((plus && v > 0 ? "+" : "") + QString::number(v, 'f', d));
}
bool NumberEdit::event(QEvent* e) {
    if (editing_ && e->type() == QEvent::ShortcutOverride) {
        e->accept();
        return true;
    }
    return QLineEdit::event(e);
}
void NumberEdit::beginEdit() {
    if (!isEnabled())
        return;
    editing_ = true;
    setReadOnly(false);
    setText(QString::number(value_, 'f', inputDecimals));
    setFocus();
    selectAll();
}
void NumberEdit::mousePressEvent(QMouseEvent* e) {
    if (!editing_ && isEnabled()) {
        beginEdit();
        e->accept();
        return;
    }
    QLineEdit::mousePressEvent(e);
}
void NumberEdit::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape) {
        finish(false);
        e->accept();
        return;
    }
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        finish(true);
        e->accept();
        return;
    }
    QLineEdit::keyPressEvent(e);
}
void NumberEdit::focusOutEvent(QFocusEvent* e) {
    finish(true);
    QLineEdit::focusOutEvent(e);
}
void NumberEdit::finish(bool apply) {
    if (!editing_)
        return;
    QString raw = text().trimmed().replace(',', '.');
    editing_ = false;
    setReadOnly(true);
    if (apply && !raw.isEmpty()) {
        bool ok = false;
        double v = raw.toDouble(&ok);
        if (ok && std::isfinite(v) && edited)
            edited(std::clamp(v, minimum, maximum));
    }
    display(value_, decimals_, plus_);
}
ParameterSlider::ParameterSlider(const Parameter& s, QWidget* p)
    : QWidget(p), spec_(s), value_(s.defaultValue), pending_(value_) {
    setFixedSize(150, 32);
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(QString::fromStdString(s.label));
    reset_ = new QToolButton(this);
    reset_->setText(QString::fromUtf8("↺"));
    reset_->setAutoRaise(true);
    reset_->setFixedSize(22, 22);
    reset_->setToolTip(tr("还原默认值：%1").arg(s.defaultValue));
    connect(reset_, &QToolButton::clicked, this, [this] {
        pending_ = spec_.defaultValue;
        value_ = pending_;
        commit();
        update();
    });
    timer_.setInterval(40);
    timer_.setSingleShot(true);
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (dragging_)
            commit();
    });
}
void ParameterSlider::cancelInteraction() {
    timer_.stop();
    dragging_ = false;
    pending_ = value_;
    releaseMouse();
}
void ParameterSlider::setAmount(float v) {
    if (!dragging_)
        value_ = pending_ = v;
    reset_->setEnabled(isEnabled() && std::abs(v - spec_.defaultValue) > 1e-6f);
    update();
}
void ParameterSlider::resizeEvent(QResizeEvent*) {
    reset_->move(width() - 22, (height() - 22) / 2);
}
void ParameterSlider::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const float x0 = 6, x1 = float(width() - 28), y = height() / 2.f;
    const float span = std::max(spec_.maximum - spec_.minimum, 1e-6f), f = (value_ - spec_.minimum) / span;
    QRectF track(x0, y - 2, x1 - x0, 4);
    if (left_.isValid()) {
        QLinearGradient g(track.topLeft(), track.topRight());
        g.setColorAt(0, left_);
        g.setColorAt(.5, QColor("#dddddd"));
        g.setColorAt(1, right_);
        p.setBrush(g);
    } else
        p.setBrush(QColor("#424752"));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(track, 2, 2);
    float start = spec_.minimum < 0 && spec_.maximum > 0 ? (0 - spec_.minimum) / span : 0;
    float a = x0 + (x1 - x0) * start, b = x0 + (x1 - x0) * f;
    p.setBrush(isEnabled() ? QColor("#8d9cff") : QColor("#656975"));
    p.drawRoundedRect(QRectF(std::min(a, b), y - 2, std::abs(b - a), 4), 2, 2);
    p.setBrush(QColor("#e5e6ec"));
    p.drawEllipse(QPointF(b, y), 6.5, 6.5);
    if (hasFocus()) {
        p.setPen(QColor("#8d9cff"));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(b, y), 8, 8);
    }
}
void ParameterSlider::dragAt(float x) {
    const float f = std::clamp((x - 6) / float(width() - 34), 0.f, 1.f);
    pending_ = spec_.minimum + f * (spec_.maximum - spec_.minimum);
    value_ = pending_;
    update();
    if (!timer_.isActive())
        timer_.start();
}
void ParameterSlider::commit() {
    float submitted = pending_;
    if (spec_.step > 0)
        submitted = std::clamp(std::round(submitted / spec_.step) * spec_.step, spec_.minimum, spec_.maximum);
    if (!dragging_)
        value_ = pending_ = submitted;
    if (edited)
        edited(submitted);
    update();
}
void ParameterSlider::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton)
        return;
    beforePress_ = value_;
    dragging_ = true;
    setFocus();
    dragAt(float(e->position().x()));
    e->accept();
}
void ParameterSlider::mouseMoveEvent(QMouseEvent* e) {
    if (dragging_)
        dragAt(float(e->position().x()));
}
void ParameterSlider::mouseReleaseEvent(QMouseEvent* e) {
    if (!dragging_)
        return;
    dragAt(float(e->position().x()));
    timer_.stop();
    dragging_ = false;
    commit();
    e->accept();
}
void ParameterSlider::mouseDoubleClickEvent(QMouseEvent* e) {
    cancelInteraction();
    value_ = pending_ = beforePress_;
    commit();
    if (requestEditor)
        requestEditor();
    e->accept();
}
void ParameterSlider::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) {
        if (requestEditor)
            requestEditor();
        e->accept();
        return;
    }
    int direction = (e->key() == Qt::Key_Left || e->key() == Qt::Key_Down)  ? -1
                    : (e->key() == Qt::Key_Right || e->key() == Qt::Key_Up) ? 1
                                                                            : 0;
    if (direction) {
        float step = std::max(.1f, (spec_.maximum - spec_.minimum) / 1000);
        pending_ =
            std::round(std::clamp(value_ + direction * step, spec_.minimum, spec_.maximum) / step) * step;
        commit();
        e->accept();
        return;
    }
    QWidget::keyPressEvent(e);
}
void ParameterSlider::wheelEvent(QWheelEvent* e) {
    e->ignore();
}
ParameterRow::ParameterRow(const Parameter& spec, QWidget* p) : QWidget(p), spec_(spec) {
    setObjectName("row-" + QString::fromStdString(spec.key));
    setMinimumHeight(38);
    auto* box = new QHBoxLayout(this);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(12);
    auto* label = new QLabel(QString::fromStdString(spec.label), this);
    label->setMinimumWidth(0);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    label->setToolTip(label->text());
    box->addWidget(label, 1);
    slider = new ParameterSlider(spec, this);
    slider->setObjectName("slider-" + QString::fromStdString(spec.key));
    box->addWidget(slider);
    number = new NumberEdit(this);
    number->setObjectName("value-" + QString::fromStdString(spec.key));
    number->minimum = spec.minimum;
    number->maximum = spec.maximum;
    float span = spec.maximum - spec.minimum;
    number->inputDecimals = span >= 50 ? 0 : span >= 2 ? 1 : span >= .2 ? 2 : 3;
    box->addWidget(number);
    auto notify = [this, spec](float v) {
        if (spec.step > 0)
            v = std::clamp(std::round(v / spec.step) * spec.step, spec.minimum, spec.maximum);
        if (edited)
            edited(v);
    };
    slider->edited = notify;
    slider->requestEditor = [this] { number->beginEdit(); };
    number->edited = [notify](double v) { notify(float(v)); };
    if (spec.key == "temperature")
        slider->setColors(QColor("#4f8bff"), QColor("#ffb547"));
    if (spec.key == "tint")
        slider->setColors(QColor("#4cd964"), QColor("#ff5ac8"));
    if (spec.key == "vibrance" || spec.key == "saturation")
        slider->setColors(QColor("#777777"), QColor("#ff5a5a"));
    setAmount(spec.defaultValue);
}
ParameterRow::~ParameterRow() {
    slider->cancelInteraction();
    number->cancelEdit();
    slider->edited = {};
    slider->requestEditor = {};
    number->edited = {};
    edited = {};
}
void ParameterRow::setAmount(float v) {
    slider->setAmount(v);
    int d = spec_.step > 0 && spec_.step < 1 ? 2 : 0;
    number->display(v, d, objectName().contains("mixer") || objectName().contains("blackWhiteMix"));
}
CurveEditor::CurveEditor(QWidget* p) : QWidget(p) {
    setMinimumHeight(200);
    setMaximumHeight(240);
    setMouseTracking(true);
    sendTimer_.setInterval(40);
    sendTimer_.setSingleShot(true);
    releaseTimer_.setInterval(250);
    releaseTimer_.setSingleShot(true);
    connect(&sendTimer_, &QTimer::timeout, this, [this] { send(); });
    connect(&releaseTimer_, &QTimer::timeout, this, [this] {
        if (active_ < 0) {
            draft_ = false;
            points_ = model_;
            update();
        }
    });
    veyra::engine::ColorCurve c;
    setCurve(c, 0);
}
void CurveEditor::cancelInteraction() {
    sendTimer_.stop();
    releaseTimer_.stop();
    active_ = -1;
    draft_ = false;
    points_ = model_;
    releaseMouse();
    update();
}
QRectF CurveEditor::graph() const {
    return QRectF(rect()).adjusted(12, 12, -12, -12);
}
void CurveEditor::setCurve(const veyra::engine::ColorCurve& c, int ch) {
    model_.assign(c.points.begin(), c.points.begin() + c.count);
    if (ch != channel_) {
        active_ = -1;
        draft_ = false;
        sendTimer_.stop();
        releaseTimer_.stop();
    }
    channel_ = ch;
    if (!draft_)
        points_ = model_;
    update();
}
int CurveEditor::nearest(QPointF q) const {
    auto r = graph();
    int result = -1;
    double dist = 256;
    for (size_t i = 0; i < points_.size(); ++i) {
        QPointF a(r.left() + points_[i].x * r.width(), r.bottom() - points_[i].y * r.height());
        double d = QPointF::dotProduct(q - a, q - a);
        if (d < dist) {
            dist = d;
            result = int(i);
        }
    }
    return result;
}
void CurveEditor::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    auto r = graph();
    p.fillRect(rect(), QColor("#17191e"));
    p.setPen(QColor("#30343c"));
    for (int i = 0; i <= 4; ++i) {
        p.drawLine(QPointF(r.left() + r.width() * i / 4, r.top()),
                   QPointF(r.left() + r.width() * i / 4, r.bottom()));
        p.drawLine(QPointF(r.left(), r.top() + r.height() * i / 4),
                   QPointF(r.right(), r.top() + r.height() * i / 4));
    }
    p.setPen(QColor("#545966"));
    p.drawLine(r.bottomLeft(), r.topRight());
    QColor color = QColor(QStringList{"#e7e7ea", "#ff5a5a", "#4cd964", "#4f8bff"}[channel_]);
    veyra::engine::ColorCurve c;
    c.count = int(points_.size());
    std::copy(points_.begin(), points_.end(), c.points.begin());
    QPolygonF line;
    for (int i = 0; i <= 128; ++i) {
        float y = Tables::curveValue(c, float(i) / 128);
        line << QPointF(r.left() + r.width() * i / 128, r.bottom() - std::clamp(y, 0.f, 1.f) * r.height());
    }
    p.setPen(QPen(color, 2));
    p.drawPolyline(line);
    for (size_t i = 0; i < points_.size(); ++i) {
        p.setBrush(int(i) == active_ ? color : QColor("#17191e"));
        p.drawEllipse(QPointF(r.left() + points_[i].x * r.width(), r.bottom() - points_[i].y * r.height()),
                      int(i) == active_ ? 7 : 5.5, int(i) == active_ ? 7 : 5.5);
    }
}
void CurveEditor::send() {
    if (draft_ && edited)
        edited(points_);
}
void CurveEditor::movePoint(QPointF q) {
    if (active_ < 0)
        return;
    auto r = graph();
    float x = std::clamp(float((q.x() - r.left()) / r.width()), 0.f, 1.f),
          y = std::clamp(float((r.bottom() - q.y()) / r.height()), 0.f, 1.f);
    if (active_ == 0)
        x = 0;
    else if (size_t(active_) == points_.size() - 1)
        x = 1;
    else {
        float lo = points_[active_ - 1].x + .01f, hi = points_[active_ + 1].x - .01f;
        x = lo <= hi ? std::clamp(x, lo, hi) : points_[active_].x;
    }
    points_[active_] = {x, y};
    draft_ = true;
    update();
    if (!sendTimer_.isActive())
        sendTimer_.start();
}
void CurveEditor::mousePressEvent(QMouseEvent* e) {
    int i = nearest(e->position());
    if (e->button() == Qt::RightButton) {
        if (i > 0 && size_t(i) < points_.size() - 1) {
            sendTimer_.stop();
            releaseTimer_.stop();
            active_ = -1;
            points_.erase(points_.begin() + i);
            draft_ = true;
            send();
            releaseTimer_.start();
            update();
        }
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    releaseTimer_.stop();
    if (i < 0) {
        auto r = graph();
        float x = std::clamp(float((e->position().x() - r.left()) / r.width()), 0.f, 1.f);
        if (points_.size() >= 8 ||
            std::any_of(points_.begin(), points_.end(), [x](auto p) { return std::abs(p.x - x) < .01f; }))
            return;
        veyra::engine::ColorCurve c;
        c.count = int(points_.size());
        std::copy(points_.begin(), points_.end(), c.points.begin());
        points_.push_back({x, std::clamp(Tables::curveValue(c, x), 0.f, 1.f)});
        std::sort(points_.begin(), points_.end(), [](auto a, auto b) { return a.x < b.x; });
        for (size_t j = 0; j < points_.size(); ++j)
            if (points_[j].x == x)
                i = int(j);
    }
    active_ = i;
    draft_ = true;
    movePoint(e->position());
}
void CurveEditor::mouseMoveEvent(QMouseEvent* e) {
    if (active_ >= 0 && (e->buttons() & Qt::LeftButton))
        movePoint(e->position());
}
void CurveEditor::mouseReleaseEvent(QMouseEvent*) {
    sendTimer_.stop();
    send();
    active_ = -1;
    releaseTimer_.start();
    update();
}
ColorWheel::ColorWheel(QWidget* p) : QWidget(p) {
    setFixedSize(132, 132);
    setAccessibleName(tr("色相和饱和度色轮"));
}
void ColorWheel::setWheel(const veyra::engine::ColorGradingWheel& w) {
    value_ = w;
    update();
}
void ColorWheel::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QRectF r = QRectF(rect()).adjusted(7, 7, -7, -7);
    for (int i = 0; i < 360; ++i) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor::fromHslF(i / 360., 1, .5));
        p.drawPie(r, -i * 16, -24);
    }
    QRadialGradient gradient(r.center(), r.width() / 2);
    gradient.setColorAt(0, QColor("#d3d4d9"));
    gradient.setColorAt(1, QColor(211, 212, 217, 0));
    p.setBrush(gradient);
    p.drawEllipse(r);
    double a = value_.hue * std::numbers::pi / 180;
    QPointF q = r.center() + QPointF(std::cos(a), std::sin(a)) * (r.width() / 2 * value_.saturation / 100);
    p.setBrush(QColor("#f7f7fa"));
    p.setPen(QPen(QColor("#17191e"), 2));
    p.drawEllipse(q, 5, 5);
}
void ColorWheel::pick(QPointF q) {
    auto r = QRectF(rect()).adjusted(7, 7, -7, -7);
    QPointF d = (q - r.center()) / (r.width() / 2);
    float s = std::min(100.f, float(std::hypot(d.x(), d.y()) * 100));
    float h = s < .001f ? value_.hue
                        : float(std::fmod(std::atan2(d.y(), d.x()) * 180 / std::numbers::pi + 360, 360));
    if (edited)
        edited(h, s, value_.luminance);
}
void ColorWheel::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton) {
        dragging_ = true;
        pick(e->position());
    }
}
void ColorWheel::mouseMoveEvent(QMouseEvent* e) {
    if (dragging_ && (e->buttons() & Qt::LeftButton))
        pick(e->position());
}
void ColorWheel::mouseDoubleClickEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && edited)
        edited(0, 0, 0);
}
} // namespace bc
