#include "ColorFilter.h"
#include "ui/ColorPanel.h"
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>
#include <obs-frontend-api.h>
#include <util/bmem.h>

OBS_DECLARE_MODULE()

namespace {
constexpr const char* dockId = "seif-standalone-color";
using Source = std::unique_ptr<obs_source_t, decltype(&obs_source_release)>;

class ColorDock final : public QWidget {
  public:
    explicit ColorDock(QString directory) {
        setMinimumWidth(360);
        sources_ = new QComboBox(this);
        sources_->setAccessibleName("OBS 来源或场景");
        attach_ = new QPushButton("添加调色滤镜", this);
        attach_->setObjectName("seif-color-attach");
        state_ = new QLabel(this);
        state_->setWordWrap(true);
        resume_ = new QPushButton("恢复旧版调色", this);
        resume_->setObjectName("seif-color-resume");
        controller_ = new bc::ColorController(std::move(directory), this);
        auto* layout = new QVBoxLayout(this);
        layout->addWidget(sources_);
        layout->addWidget(attach_);
        layout->addWidget(state_);
        layout->addWidget(resume_);
        layout->addWidget(new bc::ColorPanel(controller_, this, bc::ColorPanel::PowerControl::ObsFilter), 1);

        connect(sources_, &QComboBox::currentIndexChanged, this, [this] {
            controller_->setCompared(false);
            sourceId_ = sources_->currentData().toString();
            filterId_.clear();
            sync();
        });
        connect(attach_, &QPushButton::clicked, this, [this] {
            auto source = selectedSource();
            if (!source)
                return;
            if (auto filter = colorFilter(source.get())) {
                const auto originalSource = sourceId_;
                const auto sourceName = QString::fromUtf8(obs_source_get_name(source.get()));
                if (QMessageBox::question(this, "移除调色滤镜",
                                          QStringLiteral("移除「%1」的 %2 滤镜？此滤镜的参数将随之删除。")
                                              .arg(sourceName, QString::fromUtf8(bc::ColorOnlyName)),
                                          QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
                    return;
                auto current = colorFilter(source.get());
                if (sourceId_ != originalSource || obs_source_removed(source.get()) || current.get() != filter.get())
                    return;
                controller_->setCompared(false);
                obs_source_filter_remove(source.get(), filter.get());
            } else {
                Source added(obs_source_create(bc::FilterId, bc::ColorOnlyName, nullptr, nullptr), obs_source_release);
                if (added)
                    obs_source_filter_add(source.get(), added.get());
            }
            sync();
        });
        connect(resume_, &QPushButton::clicked, this, [this] {
            if (boundFilter())
                controller_->setEnabled(true);
            sync();
        });
        controller_->setApply([this](const bc::Settings& settings) {
            if (auto f = boundFilter()) {
                auto* data = obs_data_create();
                obs_data_set_int(data, "schema_version", 1);
                obs_data_set_string(data, bc::SettingsKey, bc::encodeSettings(settings).c_str());
                obs_source_update(f.get(), data);
                obs_data_release(data);
            }
        });
        connect(controller_, &bc::ColorController::comparisonChanged, this, [this](bool enabled) {
            if (auto f = boundFilter()) {
                calldata_t cd;
                calldata_init(&cd);
                calldata_set_bool(&cd, "enabled", enabled);
                proc_handler_call(obs_source_get_proc_handler(f.get()), "bc_compare", &cd);
                calldata_free(&cd);
            }
        });
        refresh();
        auto* timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this] { refresh(); });
        timer->start(750);
    }

    ~ColorDock() override {
        controller_->setCompared(false);
        controller_->setApply({});
    }

  private:
    Source selectedSource() const {
        Source selected(sourceId_.isEmpty() ? nullptr : obs_get_source_by_uuid(sourceId_.toUtf8().constData()),
                        obs_source_release);
        if (selected && obs_source_removed(selected.get()))
            selected.reset();
        return selected;
    }
    Source colorFilter(obs_source_t* source) const {
        obs_source_t* found = nullptr;
        if (source)
            obs_source_enum_filters(source, [](obs_source_t*, obs_source_t* f, void* data) {
                auto& selected = *static_cast<obs_source_t**>(data);
                if (!selected && QByteArrayView(obs_source_get_unversioned_id(f)) == bc::FilterId)
                    selected = obs_source_get_ref(f);
            }, &found);
        return Source(found, obs_source_release);
    }
    Source boundFilter() const {
        auto source = selectedSource();
        auto f = colorFilter(source.get());
        if (f && QString::fromUtf8(obs_source_get_uuid(f.get())) != filterId_)
            f.reset();
        return f;
    }
    void refresh() {
        QList<QPair<QString, QString>> available;
        const auto add = [](void* data, obs_source_t* source) {
            if (obs_source_removed(source) || !(obs_source_get_output_flags(source) & OBS_SOURCE_VIDEO))
                return true;
            auto& list = *static_cast<QList<QPair<QString, QString>>*>(data);
            const auto id = QString::fromUtf8(obs_source_get_uuid(source));
            const auto entry = qMakePair(QString::fromUtf8(obs_source_get_name(source)), id);
            if (!list.contains(entry))
                list.append(entry);
            return true;
        };
        obs_enum_sources(add, &available);
        obs_enum_scenes(add, &available);
        if (sourceList_ != available || sources_->count() == 0) {
            sourceList_ = std::move(available);
            const QSignalBlocker blocked(sources_);
            sources_->clear();
            sources_->addItem("选择有画面的来源或场景", QString{});
            for (const auto& [name, id] : sourceList_)
                sources_->addItem(name, id);
            const int index = sources_->findData(sourceId_);
            sources_->setCurrentIndex(index < 0 ? 0 : index);
            if (index < 0) {
                controller_->setCompared(false);
                sourceId_.clear();
            }
        }
        sync();
    }
    void sync() {
        auto source = selectedSource();
        auto filter = colorFilter(source.get());
        attach_->setEnabled(bool(source));
        attach_->setText(filter ? "移除调色滤镜…" : "添加调色滤镜");
        if (!filter) {
            resume_->hide();
            state_->hide();
            controller_->setCompared(false);
            filterId_.clear();
            if (controller_->contextIdentity() != sourceId_ || controller_->available())
                controller_->setContext(sourceId_, {}, false);
            return;
        }
        const auto id = QString::fromUtf8(obs_source_get_uuid(filter.get()));
        auto* data = obs_source_get_settings(filter.get());
        bc::Settings settings;
        std::string error;
        const bool valid = bc::decodeSettings(obs_data_get_string(data, bc::SettingsKey), settings, error);
        obs_data_release(data);
        if (filterId_ != id || controller_->available() != valid) {
            controller_->setCompared(false);
            filterId_ = id;
            controller_->setContext(id, settings, valid);
        } else if (valid) {
            controller_->externalUpdate(settings);
        }
        const bool legacyPaused = valid && !settings.enabled;
        const bool obsPaused = !obs_source_enabled(filter.get());
        resume_->setVisible(legacyPaused);
        state_->setVisible(legacyPaused || obsPaused);
        if (legacyPaused) {
            state_->setText("此来源的调色在旧版中已停用。");
        } else if (obsPaused) {
            controller_->setCompared(false);
            state_->setText("滤镜已停用。可在 OBS 滤镜列表中点击眼睛恢复。");
        }
        calldata_t cd;
        calldata_init(&cd);
        proc_handler_call(obs_source_get_proc_handler(filter.get()), "bc_status", &cd);
        controller_->setRuntimeStatus(QString::fromUtf8(calldata_string(&cd, "message")));
        calldata_free(&cd);
    }

    QComboBox* sources_;
    QPushButton *attach_, *resume_;
    QLabel* state_;
    bc::ColorController* controller_;
    QList<QPair<QString, QString>> sourceList_;
    QString sourceId_, filterId_;
};

QPointer<ColorDock> dock;
} // namespace

MODULE_EXPORT const char* obs_module_name() {
    return bc::ColorOnlyName;
}

bool obs_module_load() {
    bc::registerColorFilter();
    return true;
}

void obs_module_post_load() {
    if (dock || !qobject_cast<QApplication*>(QCoreApplication::instance()))
        return;
    char* path = obs_module_config_path("");
    auto* panel = new ColorDock(QString::fromUtf8(path ? path : ""));
    bfree(path);
    if (obs_frontend_add_dock_by_id(dockId, bc::ColorOnlyName, panel))
        dock = panel;
    else
        delete panel;
}

void obs_module_unload() {
    if (dock)
        obs_frontend_remove_dock(dockId);
}
