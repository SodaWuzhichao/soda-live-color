#pragma once
#include "core/ColorDocument.h"
#include "veyra/engine/ColorLut.h"
#include <QObject>
#include <QStringList>
#include <functional>
#include <map>
#include <memory>
namespace bc {
class ColorController : public QObject {
    Q_OBJECT
  public:
    explicit ColorController(QString dataDirectory, QObject* parent = nullptr);
    ~ColorController() override;
    const Settings& settings() const {
        return document().settings();
    }
    const ColorDocument& document() const;
    QString dataDirectory() const {
        return directory_;
    }
    QString contextIdentity() const {
        return context_;
    }
    QString runtimeStatus() const {
        return runtimeStatus_;
    }
    void setRuntimeStatus(QString);
    void setContext(QString identity, const Settings&, bool available = true);
    void externalUpdate(const Settings&);
    bool available() const {
        return available_;
    }
    void setApply(std::function<void(const Settings&)> fn) {
        apply_ = std::move(fn);
    }
    void change(const Settings&, bool coalesce = false);
    void setParameter(const QString&, double, bool coalesce = true);
    void setEnabled(bool);
    void reset(int group);
    void undo();
    void redo();
    void copy();
    void paste();
    bool hasCopy() const {
        return bool(clipboard_);
    }
    void setCompared(bool);
    bool compared() const {
        return compared_;
    }
    QStringList lutNames() const;
    bool importLut(const QString&);
    void selectLut(const QString&);
    std::shared_ptr<const veyra::engine::ColorLutData> selectedLut() const;
    QStringList lookNames() const;
    bool saveLook(const QString&, bool replace = false);
    bool useLook(int);
    bool deleteLook(int);
    bool importLook(const QString&, bool replace = false);
    bool exportLook(int, const QString&);
  signals:
    void changed();
    void contextChanged();
    void libraryChanged();
    void error(const QString&);
    void comparisonChanged(bool);
    void runtimeStatusChanged();

  private:
    ColorDocument& mutableDocument();
    void publish();
    bool loadLooks();
    bool storeLooks(const std::vector<Look>&);
    void notifyLibraries();
    QString directory_, context_ = "preview";
    QString runtimeStatus_;
    std::map<QString, ColorDocument> documents_;
    std::unique_ptr<Settings> clipboard_;
    std::vector<Look> looks_;
    bool looksHealthy_ = true, available_ = true, compared_ = false;
    std::function<void(const Settings&)> apply_;
    mutable QString cachedLutName_;
    mutable qint64 cachedLutStamp_ = -1, cachedLutSize_ = -1;
    mutable std::shared_ptr<const veyra::engine::ColorLutData> cachedLut_;
};
} // namespace bc
