#pragma once
#include "core/Parameters.h"
#include <chrono>
#include <deque>
namespace bc {
class ColorDocument {
  public:
    const Settings& settings() const {
        return current_;
    }
    bool commit(const Settings&, bool coalesce = false, int64_t nowMs = -1);
    void synchronize(const Settings&); // An external source change starts a fresh history.
    bool undo();
    bool redo();
    bool canUndo() const {
        return !undo_.empty();
    }
    bool canRedo() const {
        return !redo_.empty();
    }
    uint64_t revision() const {
        return revision_;
    }

  private:
    Settings current_;
    std::deque<Settings> undo_, redo_;
    uint64_t revision_ = 0;
    int64_t lastMs_ = -1;
    bool merge_ = false;
};
struct Look {
    std::string name;
    Settings settings;
};
std::string encodeLook(const Look&);
bool decodeLook(std::string_view, Look&, std::string& error);
} // namespace bc
