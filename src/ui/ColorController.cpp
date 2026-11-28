#include "ui/ColorController.h"
#include "core/LutFile.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPointer>
#include <QSaveFile>
#include <sstream>
namespace bc {
namespace {
auto& controllers() {
    static std::vector<QPointer<ColorController>> instances;
    return instances;
}
bool readBounded(const QString& path, qint64 limit, QByteArray& out) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > limit)
        return false;
    out = f.read(limit + 1);
    return out.size() <= limit && f.atEnd();
}
bool writeAtomic(const QString& path, const QByteArray& bytes) {
    QSaveFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit();
}
bool validLookName(const QString& name) {
    if (name.trimmed().isEmpty() || name.size() > 48)
        return false;
    for (auto c : name)
        if (c.unicode() < 32)
            return false;
    return true;
}
} // namespace
ColorController::ColorController(QString d, QObject* parent) : QObject(parent), directory_(std::move(d)) {
    directory_ = QDir(directory_).absolutePath();
    documents_.try_emplace(context_);
    QDir().mkpath(directory_ + "/luts");
    loadLooks();
    controllers().emplace_back(this);
}
ColorController::~ColorController() {
    std::erase_if(controllers(), [this](const auto& p) { return !p || p == this; });
}
void ColorController::notifyLibraries() {
    const auto directory = directory_;
    const auto looks = looks_;
    const auto healthy = looksHealthy_;
    auto instances = controllers();
    QPointer<ColorController> self(this);
    for (const auto& other : instances)
        if (other && other != self && other->directory_ == directory) {
            other->looks_ = looks;
            other->looksHealthy_ = healthy;
            emit other->libraryChanged();
        }
    if (self)
        emit self->libraryChanged();
}
ColorDocument& ColorController::mutableDocument() {
    return documents_[context_];
}
const ColorDocument& ColorController::document() const {
    return documents_.at(context_);
}
void ColorController::setContext(QString id, const Settings& s, bool available) {
    setCompared(false);
    if (id != context_) {
        setRuntimeStatus({});
        emit contextChanged();
    }
    context_ = std::move(id);
    auto [it, inserted] = documents_.try_emplace(context_);
    if (inserted || it->second.settings() != s)
        it->second.synchronize(s);
    available_ = available;
    emit changed();
}
void ColorController::setRuntimeStatus(QString status) {
    if (runtimeStatus_ == status)
        return;
    runtimeStatus_ = std::move(status);
    emit runtimeStatusChanged();
}
void ColorController::externalUpdate(const Settings& s) {
    if (settings() == s)
        return;
    emit contextChanged();
    mutableDocument().synchronize(s);
    emit changed();
}
void ColorController::publish() {
    if (apply_)
        apply_(settings());
    emit changed();
}
void ColorController::change(const Settings& s, bool coalesce) {
    if (!available_)
        return;
    if (auto e = validate(s); !e.empty()) {
        emit error(QString::fromStdString(e));
        return;
    }
    if (settings() == s)
        return;
    if (mutableDocument().commit(s, coalesce))
        publish();
}
void ColorController::setParameter(const QString& key, double v, bool coalesce) {
    auto next = settings();
    if (setValue(next, key.toStdString(), float(v)))
        change(next, coalesce);
}
void ColorController::setEnabled(bool v) {
    auto next = settings();
    next.enabled = v;
    change(next);
}
void ColorController::reset(int g) {
    auto next = settings();
    if (resetGroup(next, g))
        change(next);
}
void ColorController::undo() {
    if (available_ && mutableDocument().undo())
        publish();
}
void ColorController::redo() {
    if (available_ && mutableDocument().redo())
        publish();
}
void ColorController::copy() {
    if (!available_)
        return;
    clipboard_ = std::make_unique<Settings>(settings());
    emit changed();
}
void ColorController::paste() {
    if (!available_ || !clipboard_)
        return;
    auto s = *clipboard_;
    s.enabled = settings().enabled;
    change(s);
}
void ColorController::setCompared(bool v) {
    if (v == compared_)
        return;
    compared_ = v;
    emit comparisonChanged(v);
}
QStringList ColorController::lutNames() const {
    return QDir(directory_ + "/luts").entryList({"*.cube", "*.png"}, QDir::Files, QDir::Name);
}
bool ColorController::importLut(const QString& path) {
    QByteArray bytes;
    if (!readBounded(path, LutFileLimit, bytes) || bytes.isEmpty()) {
        emit error(tr("LUT为空、不可读或超过8MiB"));
        return false;
    }
    auto info = QFileInfo(path);
    if (!decodeLutFile(info.fileName(), bytes).valid()) {
        emit error(tr("无法读取 LUT。请选择有效的 .cube 或不透明的 PNG 色卡。"));
        return false;
    }
    const QString extension = "." + info.suffix().toLower();
    const QString base = info.completeBaseName().left(80);
    QString name = base + extension;
    Settings check;
    if (!check.setLutName(name.toStdWString()) || !validate(check).empty()) {
        emit error(tr("LUT文件名无效"));
        return false;
    }
    QString target = directory_ + "/luts/" + name;
    QFile existing(target);
    if (existing.exists()) {
        QByteArray old;
        if (!readBounded(target, LutFileLimit, old)) {
            emit error(tr("现有LUT无法读取"));
            return false;
        }
        if (old != bytes) {
            name = base + "-" +
                   QString::fromLatin1(
                       QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex().left(12)) +
                   extension;
            target = directory_ + "/luts/" + name;
        }
    }
    // Hash-qualified conflicts are immutable: never overwrite a different asset.
    if (QFile::exists(target)) {
        QByteArray old;
        if (!readBounded(target, LutFileLimit, old) || old != bytes) {
            emit error(tr("LUT资源冲突，未覆盖"));
            return false;
        }
    } else if (!writeAtomic(target, bytes)) {
        emit error(tr("LUT保存失败"));
        return false;
    }
    notifyLibraries();
    selectLut(name);
    return true;
}
void ColorController::selectLut(const QString& name) {
    auto next = settings();
    if (!next.setLutName(name.toStdWString()) || !validate(next).empty()) {
        emit error(tr("LUT名字无效"));
        return;
    }
    if (!name.isEmpty() && !QFileInfo::exists(directory_ + "/luts/" + name)) {
        emit error(tr("找不到LUT资源：%1").arg(name));
        return;
    }
    if (QString::fromStdWString(settings().lutNameString()) != name &&
        name.endsWith(".png", Qt::CaseInsensitive))
        next.lutInputSpace = Settings::kLutInputSrgb;
    change(next);
}
std::shared_ptr<const veyra::engine::ColorLutData> ColorController::selectedLut() const {
    auto name = QString::fromStdWString(settings().lutNameString());
    if (name.isEmpty())
        return {};
    QFileInfo info(directory_ + "/luts/" + name);
    qint64 stamp = info.lastModified().toMSecsSinceEpoch();
    if (cachedLutName_ == name && cachedLutStamp_ == stamp && cachedLutSize_ == info.size())
        return cachedLut_;
    cachedLutName_ = name;
    cachedLutStamp_ = stamp;
    cachedLutSize_ = info.size();
    cachedLut_.reset();
    QByteArray bytes;
    if (!readBounded(info.filePath(), LutFileLimit, bytes))
        return {};
    auto data = decodeLutFile(name, bytes);
    if (data.valid())
        cachedLut_ = std::make_shared<veyra::engine::ColorLutData>(std::move(data));
    return cachedLut_;
}
QStringList ColorController::lookNames() const {
    QStringList list;
    for (const auto& l : looks_)
        list << QString::fromStdString(l.name);
    return list;
}
bool ColorController::loadLooks() {
    QString path = directory_ + "/color-looks.v1";
    if (!QFile::exists(path))
        return true;
    QByteArray bytes;
    auto fail = [&] {
        looksHealthy_ = false;
        return false;
    };
    if (!readBounded(path, 65536, bytes))
        return fail();
    std::istringstream in{bytes.toStdString()};
    in.imbue(std::locale::classic());
    std::string magic;
    int version = 0;
    if (!(in >> magic >> version) || magic != "VEYRA_COLOR_LOOKS" || (version != 1 && version != 2))
        return fail();
    std::vector<Look> parsed;
    while (true) {
        in >> std::ws;
        if (in.eof())
            break;
        std::string name, lut;
        Settings s;
        if (!(in >> std::quoted(name)) ||
            !veyra::engine::readColorSettings(in, s, lut, version == 1 ? 18 : 19))
            return fail();
        std::wstring wide, wideName;
        if (!fromUtf8(name, wideName) || !fromUtf8(lut, wide) || !s.setLutName(wide) ||
            !validate(s).empty() || !validLookName(QString::fromStdString(name)))
            return fail();
        parsed.push_back({name, s});
        if (parsed.size() > 64)
            return fail();
    }
    looks_ = std::move(parsed);
    return true;
}
bool ColorController::storeLooks(const std::vector<Look>& next) {
    if (!looksHealthy_) {
        emit error(tr("预设库损坏，已保留原文件；请先备份并修复"));
        return false;
    }
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "VEYRA_COLOR_LOOKS 2\n";
    for (const auto& l : next)
        out << std::quoted(l.name) << ' ' << encodeSettings(l.settings) << '\n';
    auto bytes = QByteArray::fromStdString(out.str());
    if (bytes.size() > 65536 || !writeAtomic(directory_ + "/color-looks.v1", bytes)) {
        emit error(tr("预设库超过64KiB或保存失败"));
        return false;
    }
    looks_ = next;
    notifyLibraries();
    return true;
}
bool ColorController::saveLook(const QString& name, bool replace) {
    if (!validLookName(name)) {
        emit error(tr("预设名需1至48个字符"));
        return false;
    }
    auto next = looks_;
    for (auto& l : next)
        if (QString::fromStdString(l.name) == name) {
            if (!replace) {
                emit error(tr("同名预设已存在"));
                return false;
            }
            l.settings = settings();
            return storeLooks(next);
        }
    if (next.size() >= 64) {
        emit error(tr("最多64套预设"));
        return false;
    }
    next.push_back({name.toStdString(), settings()});
    return storeLooks(next);
}
bool ColorController::useLook(int index) {
    if (index < 0 || size_t(index) >= looks_.size())
        return false;
    auto next = looks_[index].settings;
    next.enabled = settings().enabled;
    change(next);
    return true;
}
bool ColorController::deleteLook(int index) {
    if (index < 0 || size_t(index) >= looks_.size())
        return false;
    auto next = looks_;
    next.erase(next.begin() + index);
    return storeLooks(next);
}
bool ColorController::importLook(const QString& path, bool replace) {
    QByteArray bytes;
    if (!readBounded(path, 65536, bytes)) {
        emit error(tr("预设不可读或超过64KiB"));
        return false;
    }
    Look l;
    std::string e;
    if (!decodeLook(bytes.toStdString(), l, e)) {
        emit error(QString::fromStdString(e));
        return false;
    }
    if (!validLookName(QString::fromStdString(l.name))) {
        emit error(tr("预设名字无效"));
        return false;
    }
    auto next = looks_;
    for (auto& old : next)
        if (old.name == l.name) {
            if (!replace) {
                emit error(tr("同名预设已存在，未覆盖"));
                return false;
            }
            old = l;
            return storeLooks(next);
        }
    if (next.size() >= 64) {
        emit error(tr("最多64套预设"));
        return false;
    }
    next.push_back(l);
    return storeLooks(next);
}
bool ColorController::exportLook(int index, const QString& path) {
    if (index < 0 || size_t(index) >= looks_.size())
        return false;
    if (!writeAtomic(path, QByteArray::fromStdString(encodeLook(looks_[index])))) {
        emit error(tr("导出失败，原文件未替换"));
        return false;
    }
    return true;
}
} // namespace bc
