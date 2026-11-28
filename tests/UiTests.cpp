#include "ui/ColorPanel.h"
#include <QRegularExpression>
#include <QImage>
#include <QFile>
#include <QInputDialog>
#include <QScrollArea>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
using namespace bc;
class PanelTests : public QObject {
    Q_OBJECT
  private slots:
    void runtimeStatusKeepsPendingEditor() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        ColorPanel panel(&c);
        panel.show();
        auto* field = panel.findChild<QLineEdit*>("value-exposure");
        QTest::mouseClick(field, Qt::LeftButton);
        QTest::keyClicks(field, "2.5");
        c.setRuntimeStatus("HDR bypass test");
        QCOMPARE(panel.findChild<QLabel*>("colour-status")->text(), QString("HDR bypass test"));
        QTest::keyClick(field, Qt::Key_Return);
        QCOMPARE(c.settings().exposure, 2.5f);
        c.setContext("another", Settings{});
        QVERIFY(c.runtimeStatus().isEmpty());
    }
    void modalSaveDoesNotSaveAnotherSource() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        c.setContext("A", Settings{});
        ColorPanel panel(&c);
        QTimer::singleShot(0, &panel, [&] {
            auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
            QVERIFY(dialog);
            c.setContext("B", Settings{});
            dialog->setTextValue("A preset");
            dialog->accept();
        });
        panel.findChild<QPushButton*>("colour-look-save")->click();
        QVERIFY(c.lookNames().isEmpty());
    }
    void manageDialogFollowsPanelLifetime() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        auto* panel = new ColorPanel(&c);
        panel->findChild<QPushButton*>("colour-look-manage")->click();
        QPointer<QDialog> dialog = panel->findChild<QDialog*>();
        QVERIFY(dialog);
        delete panel;
        QVERIFY(dialog.isNull());
    }
    void sharedLibraryDoesNotLoseOtherPanelsPresets() {
        QTemporaryDir dir;
        ColorController a(dir.path()), b(dir.path());
        QVERIFY(a.saveLook("A"));
        QCOMPARE(b.lookNames(), QStringList{"A"});
        b.setParameter("exposure", .5, false);
        QVERIFY(b.saveLook("B"));
        QCOMPARE(a.lookNames(), (QStringList{"A", "B"}));
        QVERIFY(a.deleteLook(0));
        QCOMPARE(b.lookNames(), QStringList{"B"});
        ColorController reopened(dir.path());
        QCOMPARE(reopened.lookNames(), QStringList{"B"});
        QVERIFY(reopened.useLook(0));
        QCOMPARE(reopened.settings().exposure, .5f);
    }
    void sourceIsolation() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        c.setContext("A", Settings{});
        c.setEnabled(true);
        c.setParameter("exposure", 1, false);
        Settings a = c.settings();
        c.setContext("B", Settings{});
        c.setEnabled(true);
        c.setParameter("exposure", 2, false);
        Settings b = c.settings();
        c.setContext("A", a);
        QCOMPARE(c.settings().exposure, 1.f);
        c.undo();
        QCOMPARE(c.settings().exposure, 0.f);
        c.setContext("B", b);
        QCOMPARE(c.settings().exposure, 2.f);
    }
    void editAndCancel() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        ColorPanel panel(&c);
        panel.resize(440, 800);
        panel.show();
        QTest::qWait(30);
        auto* field = panel.findChild<QLineEdit*>("value-exposure");
        QVERIFY(field);
        QTest::mouseClick(field, Qt::LeftButton);
        QTest::keyClicks(field, "1.35");
        QTest::keyClick(field, Qt::Key_Return);
        QVERIFY(std::abs(c.settings().exposure - 1.35f) < .001f);
        QTest::mouseClick(field, Qt::LeftButton);
        QTest::keyClicks(field, "4");
        QTest::keyClick(field, Qt::Key_Escape);
        QVERIFY(std::abs(c.settings().exposure - 1.35f) < .001f);
    }
    void compareReleasedOnHide() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        ColorPanel panel(&c);
        panel.resize(440, 800);
        panel.show();
        QTest::qWait(20);
        auto* compare = panel.findChild<QPushButton*>("colour-original-hold");
        QTest::mousePress(compare, Qt::LeftButton);
        QVERIFY(c.compared());
        panel.hide();
        QVERIFY(!c.compared());
    }
    void standalonePanelUsesObsBypassAndShowsRegionalAvailability() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        ColorPanel panel(&c, nullptr, ColorPanel::PowerControl::ObsFilter);
        QVERIFY(!panel.findChild<QCheckBox*>("colour-master"));
        auto* mix = panel.findChild<QLineEdit*>("value-gradingBlending");
        auto* balance = panel.findChild<QLineEdit*>("value-gradingBalance");
        QVERIFY(mix && balance);
        QVERIFY(!mix->isEnabled() && !balance->isEnabled());
        c.setParameter("grading.3.saturation", 35);
        QVERIFY(!mix->isEnabled() && !balance->isEnabled());
        c.setParameter("grading.0.saturation", 40);
        QVERIFY(mix->isEnabled() && balance->isEnabled());
    }
    void pngLutLoadsFromLibraryAndValidatesLayout() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        QImage identity(4, 2, QImage::Format_RGBA8888);
        for (int b = 0; b < 2; ++b)
            for (int g = 0; g < 2; ++g)
                for (int r = 0; r < 2; ++r)
                    identity.setPixelColor(b * 2 + r, g, QColor(r * 255, g * 255, b * 255));
        auto png = dir.filePath("palette.PNG");
        QVERIFY(identity.save(png, "PNG"));
        QVERIFY(c.importLut(png));
        QCOMPARE(c.lutNames(), QStringList{"palette.png"});
        QCOMPARE(c.settings().lutInputSpace, Settings::kLutInputSrgb);
        auto lut = c.selectedLut();
        QVERIFY(lut && lut->valid());
        for (int b = 0; b < 2; ++b)
            for (int g = 0; g < 2; ++g)
                for (int r = 0; r < 2; ++r) {
                    const size_t i = size_t(b * 4 + g * 2 + r) * 3;
                    QCOMPARE(lut->rgb[i], float(r));
                    QCOMPARE(lut->rgb[i + 1], float(g));
                    QCOMPARE(lut->rgb[i + 2], float(b));
                }
        ColorController reopened(dir.path());
        reopened.setContext("reopened", c.settings());
        QVERIFY(reopened.selectedLut());
        identity.setPixelColor(0, 0, Qt::transparent);
        QVERIFY(identity.save(dir.filePath("transparent.png")));
        QVERIFY(!c.importLut(dir.filePath("transparent.png")));
        QImage invalid(5, 5, QImage::Format_RGB32);
        invalid.fill(Qt::red);
        QVERIFY(invalid.save(dir.filePath("invalid.png")));
        QVERIFY(!c.importLut(dir.filePath("invalid.png")));
    }
    void defaultsAndGroups() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        ColorPanel panel(&c, nullptr, ColorPanel::PowerControl::ObsFilter);
        QCOMPARE(panel.findChildren<QPushButton*>(QRegularExpression("colour-bypass-[0-9]")).size(), 7);
        for (int i = 0; i < 8; ++i)
            QVERIFY(panel.findChild<QFrame*>("colour-section-" + QString::number(i)));
        c.setEnabled(true);
        c.setParameter("lutStrength", 40);
        c.reset(6);
        QCOMPARE(c.settings().lutStrength, 100.f);
        QVERIFY(c.settings().enabled);
    }
    void presetsAndConflict() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        c.setEnabled(true);
        c.setParameter("exposure", 1.1, false);
        QVERIFY(c.saveLook("人像"));
        QString path = dir.path() + "/export.vpcolor";
        QVERIFY(c.exportLook(0, path));
        c.reset(-1);
        QVERIFY(c.importLook(path) == false);
        QVERIFY(c.useLook(0));
        QVERIFY(std::abs(c.settings().exposure - 1.1f) < .001f);
        QVERIFY(c.settings().enabled);
        QVERIFY(c.deleteLook(0));
        QVERIFY(c.importLook(path));
        ColorController reload(dir.path());
        QCOMPARE(reload.lookNames().size(), 1);
        QVERIFY(reload.useLook(0));
        QVERIFY(!reload.settings().enabled);
        QVERIFY(std::abs(reload.settings().exposure - 1.1f) < .001f);
    }
    void pendingEditsCannotCrossSources() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        c.setContext("A", Settings{});
        ColorPanel panel(&c);
        panel.resize(440, 800);
        panel.show();
        QTest::qWait(20);
        auto* slider = static_cast<ParameterSlider*>(panel.findChild<QWidget*>("slider-exposure"));
        QVERIFY(slider);
        QTest::mousePress(slider, Qt::LeftButton, Qt::NoModifier, QPoint(105, 16), 0);
        c.setContext("B", Settings{});
        QTest::qWait(70);
        QCOMPARE(c.settings().exposure, 0.f);
        QTest::mouseRelease(slider, Qt::LeftButton, Qt::NoModifier, QPoint(105, 16), 0);
        QCOMPARE(c.settings().exposure, 0.f);
        auto* fold = panel.findChild<QPushButton*>("colour-fold-2");
        fold->click();
        auto* curve = static_cast<CurveEditor*>(panel.findChild<QWidget*>("colour-curve-canvas"));
        QVERIFY(curve);
        QTest::mousePress(curve, Qt::LeftButton, Qt::NoModifier,
                          QPoint(curve->width() / 2, curve->height() / 3), 0);
        c.setContext("C", Settings{});
        QTest::qWait(70);
        QCOMPARE(c.settings().curves[0].count, 2);
        QTest::mouseRelease(curve, Qt::LeftButton, Qt::NoModifier,
                            QPoint(curve->width() / 2, curve->height() / 3), 0);
        QTest::qWait(50);
        QCOMPARE(c.settings().curves[0].count, 2);
    }
    void pastePreservesSwitch() {
        QTemporaryDir dir;
        ColorController c(dir.path());
        c.setEnabled(true);
        c.setParameter("exposure", 2, false);
        c.copy();
        c.setEnabled(false);
        c.reset(-1);
        c.paste();
        QVERIFY(!c.settings().enabled);
        QCOMPARE(c.settings().exposure, 2.f);
    }
};
QTEST_MAIN(PanelTests)
#include "UiTests.moc"
