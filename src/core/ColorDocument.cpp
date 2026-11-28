#include "core/ColorDocument.h"
#include <algorithm>
#include <sstream>
namespace bc {
bool ColorDocument::commit(const Settings& next, bool coalesce, int64_t now) {
    if (!validate(next).empty())
        return false;
    if (next == current_)
        return true;
    if (now < 0)
        now = std::chrono::duration_cast<std::chrono::milliseconds>(
                  std::chrono::steady_clock::now().time_since_epoch())
                  .count();
    if (!(coalesce && merge_ && lastMs_ >= 0 && now - lastMs_ >= 0 && now - lastMs_ < 600)) {
        undo_.push_back(current_);
        if (undo_.size() > 64)
            undo_.pop_front();
    }
    current_ = next;
    redo_.clear();
    lastMs_ = now;
    merge_ = coalesce;
    ++revision_;
    return true;
}
void ColorDocument::synchronize(const Settings& s) {
    if (!validate(s).empty())
        return;
    current_ = s;
    undo_.clear();
    redo_.clear();
    merge_ = false;
    lastMs_ = -1;
    ++revision_;
}
bool ColorDocument::undo() {
    if (undo_.empty())
        return false;
    redo_.push_back(current_);
    current_ = undo_.back();
    undo_.pop_back();
    merge_ = false;
    ++revision_;
    return true;
}
bool ColorDocument::redo() {
    if (redo_.empty())
        return false;
    undo_.push_back(current_);
    current_ = redo_.back();
    redo_.pop_back();
    merge_ = false;
    ++revision_;
    return true;
}
std::string encodeLook(const Look& look) {
    return "VEYRA_COLOR_LOOK 2\n" + ([](const std::string& n) {
               std::ostringstream o;
               o << std::quoted(n);
               return o.str();
           })(look.name) +
           " " + encodeSettings(look.settings) + "\n";
}
bool decodeLook(std::string_view bytes, Look& out, std::string& error) {
    if (bytes.size() > 65536) {
        error = "preset exceeds 64 KiB";
        return false;
    }
    std::istringstream in{std::string(bytes)};
    in.imbue(std::locale::classic());
    std::string magic, name;
    int version = 0;
    if (!(in >> magic >> version >> std::quoted(name)) || magic != "VEYRA_COLOR_LOOK" ||
        (version != 1 && version != 2)) {
        error = "unsupported .vpcolor format";
        return false;
    }
    std::wstring wide;
    if (name.empty() || !fromUtf8(name, wide) || wide.size() > 48 ||
        std::any_of(wide.begin(), wide.end(), [](wchar_t c) { return c < 32; })) {
        error = "invalid preset name";
        return false;
    }
    std::string body((std::istreambuf_iterator<char>(in)), {});
    Settings s;
    if (!decodeSettings(body, s, error, version == 1 ? 18 : 19))
        return false;
    out = {name, s};
    return true;
}
} // namespace bc
