#include "obs/ColorFilter.h"
#include "obs/RenderTrace.h"
#include "core/Parameters.h"
#include "core/LutFile.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <graphics/vec2.h>
#include <graphics/vec4.h>
#include <memory>
#include <mutex>
#include <thread>
#include <util/platform.h>
namespace bc {
namespace {
struct Prepared {
    Settings settings;
    Tables tables;
    std::shared_ptr<veyra::engine::ColorLutData> lut;
    uint64_t revision = 0;
    std::string warning;
};
class Filter {
  public:
    obs_source_t* source;
    gs_effect_t* effect = nullptr;
    gs_texrender_t *graded = nullptr, *lowA = nullptr, *lowB = nullptr, *detailed = nullptr;
    gs_texture_t *curve = nullptr, *hue = nullptr, *lum = nullptr, *lut = nullptr;
    std::atomic<uint64_t> uploaded = 0;
    std::atomic_bool compare = false, wanted = false;
    std::shared_ptr<const Prepared> ready;
    std::shared_ptr<const veyra::engine::ColorLutData> uploadedLut;
    std::mutex mutex;
    std::condition_variable cv;
    std::thread worker;
    bool stop = false, hasRequest = false;
    Settings request;
    uint64_t requested = 0;
    int frameBlock = 4, lowWidth = 1, lowHeight = 1;
    Settings frameSettings;
    std::string status = "正在准备调色";
    std::string frameStatus;
    std::string configError;
#ifdef BC_GPU_TRACE_QA
    std::atomic<const RenderTrace*> trace{nullptr};
    const bool directDetail = qEnvironmentVariableIntValue("SEIF_QA_COLOR_DIRECT") == 1;
#endif
    void mark([[maybe_unused]] RenderStage stage) const {
#ifdef BC_GPU_TRACE_QA
        if (auto* active = trace.load())
            active->mark(active->context, stage);
#endif
    }
    explicit Filter(obs_source_t* s) : source(s) {}
    ~Filter() {
        {
            std::lock_guard lock(mutex);
            stop = true;
        }
        cv.notify_one();
        if (worker.joinable())
            worker.join();
        obs_enter_graphics();
        for (auto* t : {curve, hue, lum, lut})
            if (t)
                gs_texture_destroy(t);
        for (auto* t : {graded, lowA, lowB, detailed})
            if (t)
                gs_texrender_destroy(t);
        if (effect)
            gs_effect_destroy(effect);
        obs_leave_graphics();
    }
    void setConfigError(std::string s) {
        std::lock_guard lock(mutex);
        configError = std::move(s);
    }
    void setFrameStatus(std::string s) {
        std::lock_guard lock(mutex);
        frameStatus = std::move(s);
    }
    void queue(Settings s) {
        wanted.store(s.enabled);
        {
            std::lock_guard lock(mutex);
            request = std::move(s);
            configError.clear();
            ++requested;
            hasRequest = true;
        }
        cv.notify_one();
    }
    void work() {
        char* folder = obs_module_config_path("luts");
        QString directory = QString::fromUtf8(folder ? folder : "");
        bfree(folder);
        QDir().mkpath(directory);
        QString cachedName;
        qint64 cachedStamp = -1, cachedSize = -1;
        std::shared_ptr<veyra::engine::ColorLutData> cachedLut;
        for (;;) {
            Settings s;
            uint64_t revision;
            {
                std::unique_lock lock(mutex);
                cv.wait(lock, [this] { return stop || hasRequest; });
                if (stop)
                    return;
                s = request;
                revision = requested;
                hasRequest = false;
            }
            auto p = std::make_shared<Prepared>();
            p->settings = s;
            p->revision = revision;
            if (s.hasLut()) {
                QString name = QString::fromStdWString(s.lutNameString());
                QFileInfo info(directory + "/" + name);
                qint64 stamp = info.lastModified().toMSecsSinceEpoch();
                if (name != cachedName || stamp != cachedStamp || info.size() != cachedSize) {
                    cachedName = name;
                    cachedStamp = stamp;
                    cachedSize = info.size();
                    cachedLut.reset();
                    QFile f(info.filePath());
                    if (info.size() > 0 && info.size() <= LutFileLimit && f.open(QIODevice::ReadOnly)) {
                        auto data = decodeLutFile(name, f.read(LutFileLimit + 1));
                        if (data.valid())
                            cachedLut = std::make_shared<veyra::engine::ColorLutData>(std::move(data));
                    }
                }
                p->lut = cachedLut;
                if (!p->lut) {
                    p->warning = "LUT缺失或损坏，暂不应用LUT";
                    s.clearLut();
                    s.lutStrength = 100;
                    s.lutInputSpace = 0;
                }
            }
            p->tables = Tables::bake(s);
            auto noExposure = s;
            noExposure.exposure = 0;
            p->tables.exposureOnly = !p->tables.identity && Tables::bake(noExposure).identity;
            {
                std::lock_guard lock(mutex);
                if (stop)
                    return;
                if (revision != requested)
                    continue;
                std::atomic_store(&ready, std::shared_ptr<const Prepared>(p));
                status = p->warning;
            }
        }
    }
    gs_eparam_t* param(const char* name) {
        return gs_effect_get_param_by_name(effect, name);
    }
    void texture(const char* name, gs_texture_t* t) {
        gs_effect_set_texture(param(name), t);
    }
    void scalar(const char* name, float f) {
        gs_effect_set_float(param(name), f);
    }
    void vector2(const char* name, float x, float y) {
        vec2 v;
        vec2_set(&v, x, y);
        gs_effect_set_vec2(param(name), &v);
    }
    bool upload(const Prepared& p) {
        if (uploaded == p.revision)
            return true;
        auto create = [](int w, int h, const float* values) {
            const uint8_t* data = reinterpret_cast<const uint8_t*>(values);
            return gs_texture_create(uint32_t(w), uint32_t(h), GS_RGBA32F, 1, &data, 0);
        };
        gs_texture_t *nc = create(1024, 1, p.tables.curve.data()), *nh = create(256, 1, p.tables.hue.data()),
                     *nl = create(256, 1, p.tables.lum.data());
        // Slider edits retain the immutable LUT asset; only a changed LUT needs
        // its atlas recreated and uploaded. Curve/hue/lum tables are small.
        bool replaceLut = !lut || uploadedLut != p.lut;
        gs_texture_t* nt = lut;
        if (replaceLut) {
            std::vector<float> atlas;
            int size = p.lut ? p.lut->size : 2;
            atlas.resize(size_t(size) * size * size * 4);
            for (int z = 0; z < size; ++z)
                for (int y = 0; y < size; ++y)
                    for (int x = 0; x < size; ++x) {
                        size_t src = (size_t(z) * size * size + size_t(y) * size + x) * 3,
                               dst = (size_t(y) * size * size + size_t(z) * size + x) * 4;
                        for (int c = 0; c < 3; ++c)
                            atlas[dst + c] = p.lut ? p.lut->rgb[src + c] : float(c == 0 ? x : c == 1 ? y : z);
                        atlas[dst + 3] = 1;
                    }
            nt = create(size * size, size, atlas.data());
        }
        if (!nc || !nh || !nl || !nt) {
            for (auto* t : {nc, nh, nl})
                if (t)
                    gs_texture_destroy(t);
            if (replaceLut && nt)
                gs_texture_destroy(nt);
            setFrameStatus("GPU查表纹理分配失败；已旁路调色");
            return false;
        }
        for (auto* t : {curve, hue, lum})
            if (t)
                gs_texture_destroy(t);
        if (replaceLut && lut)
            gs_texture_destroy(lut);
        curve = nc;
        hue = nh;
        lum = nl;
        lut = nt;
        uploadedLut = p.lut;
        uploaded = p.revision;
        return true;
    }
    void constants(const Prepared& p) {
        float values[20];
        packColorGradeConstants(p.tables, values);
        const char* names[]{"row0", "row1", "row2", "controls", "flags"};
        for (int i = 0; i < 5; ++i) {
            vec4 v;
            vec4_set(&v, values[i * 4], values[i * 4 + 1], values[i * 4 + 2], values[i * 4 + 3]);
            gs_effect_set_vec4(param(names[i]), &v);
        }
        texture("colorCurve", curve);
        texture("colorHue", hue);
        texture("colorLum", lum);
        texture("colorLut", lut);
        scalar("lut_size", p.lut ? float(p.lut->size) : 2.f);
    }
    void spatialParameters(gs_texture_t* input) {
        texture("image", input);
        vector2("source_size", float(gs_texture_get_width(input)), float(gs_texture_get_height(input)));
        vector2("low_size", float(lowWidth), float(lowHeight));
        scalar("block_size", float(frameBlock));
        scalar("texture_amount", frameSettings.texture / 100);
        scalar("clarity_amount", frameSettings.clarity / 100);
        scalar("dehaze_amount", frameSettings.dehaze / 100);
        scalar(
            "ring_radius",
            float(std::max(1, (int(obs_source_get_base_height(obs_filter_get_target(source))) + 540) / 1080) *
                  2));
    }
    bool drawTo(gs_texrender_t* target, gs_texture_t* input, int w, int h, const char* technique) {
        gs_texrender_reset(target);
        if (!gs_texrender_begin_with_color_space(target, uint32_t(w), uint32_t(h), GS_CS_SRGB_16F))
            return false;
        vec4 clear;
        vec4_zero(&clear);
        gs_clear(GS_CLEAR_COLOR, &clear, 0, 0);
        gs_ortho(0, float(w), 0, float(h), -100, 100);
        gs_blend_state_push();
        gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
        bool old = gs_framebuffer_srgb_enabled();
        gs_enable_framebuffer_srgb(false);
        spatialParameters(input);
        while (gs_effect_loop(effect, technique))
            gs_draw_sprite(input, 0, uint32_t(w), uint32_t(h));
        gs_enable_framebuffer_srgb(old);
        gs_blend_state_pop();
        gs_texrender_end(target);
        return true;
    }
    void drawOutput(gs_texture_t* input, int w, int h, const char* technique) {
        gs_blend_state_push();
        gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
        const bool old = gs_framebuffer_srgb_enabled();
        gs_enable_framebuffer_srgb(true);
        texture("image", input);
        while (gs_effect_loop(effect, technique))
            gs_draw_sprite(input, 0, uint32_t(w), uint32_t(h));
        gs_enable_framebuffer_srgb(old);
        gs_blend_state_pop();
    }
    void render() {
        auto p = std::atomic_load(&ready);
        if (!p || !wanted.load() || !p->settings.enabled || p->tables.identity || compare.load()) {
            setFrameStatus({});
            obs_source_skip_video_filter(source);
            return;
        }
        obs_source_t* target = obs_filter_get_target(source);
        if (!target) {
            obs_source_skip_video_filter(source);
            return;
        }
        const gs_color_space spaces[]{GS_CS_SRGB, GS_CS_SRGB_16F, GS_CS_709_EXTENDED};
        gs_color_space space = obs_source_get_color_space(target, 3, spaces);
        if (space != GS_CS_SRGB && space != GS_CS_SRGB_16F) {
            setFrameStatus("HDR输入尚未验证；已旁路调色");
            obs_source_skip_video_filter(source);
            return;
        }
        int w = int(obs_source_get_base_width(target)), h = int(obs_source_get_base_height(target));
        if (w <= 0 || h <= 0) {
            setFrameStatus("输入源暂未输出视频帧");
            obs_source_skip_video_filter(source);
            return;
        }
        if (!upload(*p)) {
            obs_source_skip_video_filter(source);
            return;
        }
        constants(*p);
        if (!obs_source_process_filter_begin_with_color_space(source, gs_get_format_from_space(space), space,
                                                              OBS_NO_DIRECT_RENDERING))
            return;
        mark(RenderStage::ColorInput);
        gs_texrender_reset(graded);
        if (!gs_texrender_begin_with_color_space(graded, uint32_t(w), uint32_t(h), GS_CS_SRGB_16F)) {
            gs_blend_state_push();
            gs_blend_function(GS_BLEND_ONE, GS_BLEND_INVSRCALPHA);
            obs_source_process_filter_tech_end(source, effect, 0, 0, "Copy");
            gs_blend_state_pop();
            setFrameStatus("GPU画面纹理分配失败");
            return;
        }
        vec4 clear;
        vec4_zero(&clear);
        gs_clear(GS_CLEAR_COLOR, &clear, 0, 0);
        gs_ortho(0, float(w), 0, float(h), -100, 100);
        gs_blend_state_push();
        gs_blend_function(GS_BLEND_ONE, GS_BLEND_ZERO);
        obs_source_process_filter_end(source, effect, uint32_t(w), uint32_t(h));
        gs_blend_state_pop();
        gs_texrender_end(graded);
        gs_texture_t* result = gs_texrender_get_texture(graded);
        mark(RenderStage::ColorGrade);
        if (p->settings.texture != 0 || p->settings.clarity != 0 || p->settings.dehaze != 0) {
            int block = std::clamp(h / 135, 4, 32), lw = (w + block - 1) / block,
                lh = (h + block - 1) / block;
            frameBlock = block;
            lowWidth = lw;
            lowHeight = lh;
            frameSettings = p->settings;
            vector2("source_size", float(w), float(h));
            vector2("low_size", float(lw), float(lh));
            scalar("block_size", float(block));
            bool ok = drawTo(lowA, result, lw, lh, "Reduce");
            if (ok) {
                vector2("source_size", float(lw), float(lh));
                vector2("blur_step", 1, 0);
                ok = drawTo(lowB, gs_texrender_get_texture(lowA), lw, lh, "Blur");
            }
            if (ok) {
                vector2("blur_step", 0, 1);
                ok = drawTo(lowA, gs_texrender_get_texture(lowB), lw, lh, "Blur");
            }
            mark(RenderStage::ColorLow);
            if (ok) {
                vector2("source_size", float(w), float(h));
                texture("low_image", gs_texrender_get_texture(lowA));
                scalar("texture_amount", p->settings.texture / 100);
                scalar("clarity_amount", p->settings.clarity / 100);
                scalar("dehaze_amount", p->settings.dehaze / 100);
                scalar("ring_radius", float(std::max(1, (h + 540) / 1080) * 2));
#ifdef BC_GPU_TRACE_QA
                const bool useDirect = directDetail && gs_get_device_type() == GS_DEVICE_DIRECT3D_11;
                auto* targetTexture = useDirect ? gs_get_render_target() : nullptr;
                const auto targetFormat = targetTexture ? gs_texture_get_color_format(targetTexture)
                                                        : GS_UNKNOWN;
                // OBS may render a cropped scene item into an 8-bit texture.
                // Emulate the FP16 store before this second quantization on D3D11.
                const char* directTechnique = nullptr;
                if (targetFormat == GS_RGBA16F || targetFormat == GS_RGBA32F)
                    directTechnique = "Detail";
                else if (targetFormat == GS_RGBA || targetFormat == GS_BGRA)
                    directTechnique = "DetailHalfStore";
                if (directTechnique && gs_effect_get_technique(effect, directTechnique)) {
                    spatialParameters(result);
                    drawOutput(result, w, h, directTechnique);
                    mark(RenderStage::ColorDetail);
                    mark(RenderStage::ColorOutput);
                    setFrameStatus({});
                    return;
                }
#endif
                ok = drawTo(detailed, result, w, h, "Detail");
            }
            if (!ok) {
                setFrameStatus("空间效果渲染失败；已旁路整组调色");
                obs_source_skip_video_filter(source);
                return;
            }
            result = gs_texrender_get_texture(detailed);
        } else {
            mark(RenderStage::ColorLow);
        }
        mark(RenderStage::ColorDetail);
        if (!result) {
            obs_source_skip_video_filter(source);
            return;
        }
        drawOutput(result, w, h, "Copy");
        mark(RenderStage::ColorOutput);
        setFrameStatus({});
    }
};
void compareProc(void* data, calldata_t* cd) {
    static_cast<Filter*>(data)->compare.store(calldata_bool(cd, "enabled"));
}
void statusProc(void* data, calldata_t* cd) {
    auto* f = static_cast<Filter*>(data);
    std::lock_guard lock(f->mutex);
    const auto& message = !f->configError.empty()  ? f->configError
                          : f->frameStatus.empty() ? f->status
                                                   : f->frameStatus;
    calldata_set_string(cd, "message", message.c_str());
    calldata_set_int(cd, "revision", int64_t(f->uploaded.load()));
}
void update(void* data, obs_data_t* settings) {
    auto* f = static_cast<Filter*>(data);
    if (obs_data_get_int(settings, "schema_version") != 1) {
        f->setConfigError("不支持的调色设置版本，未应用");
        return;
    }
    Settings next;
    std::string error;
    if (!decodeSettings(obs_data_get_string(settings, SettingsKey), next, error)) {
        f->setConfigError("调色参数无效：" + error);
        return;
    }
    f->queue(next);
}
void* create(obs_data_t* settings, obs_source_t* source) {
    auto f = std::make_unique<Filter>(source);
    char* path = obs_module_file("effects/color-grade.effect");
    obs_enter_graphics();
    char* error = nullptr;
    f->effect = gs_effect_create_from_file(path, &error);
    for (auto** t : {&f->graded, &f->lowA, &f->lowB, &f->detailed})
        *t = gs_texrender_create(GS_RGBA16F, GS_ZS_NONE);
    obs_leave_graphics();
    bfree(path);
    if (!f->effect || !f->graded || !f->lowA || !f->lowB || !f->detailed) {
        blog(LOG_ERROR, "[Soda Live Color] GPU initialization failed: %s", error ? error : "allocation");
        bfree(error);
        return nullptr;
    }
    bfree(error);
    auto* handler = obs_source_get_proc_handler(source);
#ifdef BC_GPU_TRACE_QA
    proc_handler_add(handler, "void seif_qa_trace(in ptr trace)", [](void* p, calldata_t* data) {
        static_cast<Filter*>(p)->trace = static_cast<const RenderTrace*>(calldata_ptr(data, "trace"));
    }, f.get());
#endif
    proc_handler_add(handler, "void bc_compare(in bool enabled)", compareProc, f.get());
    proc_handler_add(handler, "void bc_status(out string message, out int revision)", statusProc, f.get());
    f->worker = std::thread([ptr = f.get()] { ptr->work(); });
    update(f.get(), settings);
    return f.release();
}
void destroy(void* data) {
    delete static_cast<Filter*>(data);
}
const char* name(void*) {
    return ColorOnlyName;
}
void defaults(obs_data_t* settings) {
    obs_data_set_default_int(settings, "schema_version", 1);
    Settings initial;
    initial.enabled = true;
    obs_data_set_default_string(settings, SettingsKey, encodeSettings(initial).c_str());
}
obs_properties_t* properties(void*) {
    auto* p = obs_properties_create();
    obs_properties_add_text(p, "panel_info",
                            QStringLiteral("使用「停靠窗口 → %1」编辑全部调色参数。")
                                .arg(QString::fromUtf8(ColorOnlyName))
                                .toUtf8()
                                .constData(),
                            OBS_TEXT_INFO);
    return p;
}
void render(void* data, gs_effect_t*) {
    static_cast<Filter*>(data)->render();
}
gs_color_space colorSpace(void* data, size_t count, const gs_color_space* preferred) {
    auto* f = static_cast<Filter*>(data);
    auto* target = obs_filter_get_target(f->source);
    if (target)
        return obs_source_get_color_space(target, count, preferred);
    return GS_CS_SRGB;
}
} // namespace
void registerColorFilter() {
    obs_source_info info{};
    info.id = FilterId;
    info.type = OBS_SOURCE_TYPE_FILTER;
    info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_SRGB;
    info.get_name = name;
    info.create = create;
    info.destroy = destroy;
    info.update = update;
    info.get_defaults = defaults;
    info.get_properties = properties;
    info.video_render = render;
    info.video_get_color_space = colorSpace;
    obs_register_source(&info);
}
} // namespace bc
