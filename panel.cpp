#include "settings.h"
#include "tray.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDBusInterface>
#include <QDBusReply>
#include <QGridLayout>
#include <QLabel>
#include <QProcess>
#include <QShortcut>
#include <QSlider>
#include <QTimer>
#include <QToolButton>

int main(int argc, char **argv) {
  QApplication app(argc, argv);
  app.setApplicationName("Phos");
  app.setApplicationDisplayName("Phos");
  app.setDesktopFileName("grappa");
  QDBusInterface kwin("org.kde.KWin", "/Effects", "org.kde.kwin.Effects");
  QSettings prefs("grappa", "paper");
  const auto args = app.arguments();
  const bool trayMode = !args.contains("--demo") && !args.contains("--test");
  const bool background = args.contains("--tray");
  app.setWindowIcon(QIcon(":/phos.svg"));
  PhosPopup panel;
  auto bus = QDBusConnection::sessionBus();
  if (trayMode) {
    if (!bus.registerService("local.Phos.Controls")) {
      if (!background) {
        QDBusInterface previous("local.Phos.Controls", "/Controls",
                                "local.Phos.Controls");
        previous.call("Show");
      }
      return 0;
    }
    bus.registerObject("/Controls", &panel, QDBusConnection::ExportScriptableSlots);
    app.setQuitOnLastWindowClosed(false);
  }
  QShortcut closePanel(QKeySequence(Qt::Key_Escape), &panel,
                       [&] { panel.close(); });
  panel.setWindowTitle("Phos");
  panel.setMinimumWidth(trayMode ? 365 : 490);
  auto grid = new QGridLayout(&panel);
  grid->setContentsMargins(34, 30, 34, 30);
  grid->setVerticalSpacing(18);
  auto enabled = new QCheckBox("Enable effect");
  enabled->setChecked(
      kwin.property("loadedEffects").toStringList().contains("grappa"));
  auto status = new QLabel;
  grid->addWidget(new QLabel("<h2>Phos</h2>"), 0, 0, 1, 2);
  grid->addWidget(enabled, 0, 2, 1, 2);
  auto sample = new QLabel(
      "<span style='font-size:24pt'>A page in daylight</span><br><br>"
      "The quick brown fox jumps over the lazy dog.<br>"
      "0123456789 &nbsp; <b>Bold</b> &nbsp; <i>Italic</i> &nbsp; "
      "<font color='#bd3827'>Red</font> &nbsp; <font "
      "color='#218659'>Green</font> &nbsp; <font color='#245ec5'>Blue</font>");
  sample->setStyleSheet(
      "background:white;color:#202020;padding:22px;font-family:serif");
  if (trayMode) {
    delete sample;
    grid->setContentsMargins(20, 16, 20, 16);
    grid->setVerticalSpacing(12);
    grid->setColumnStretch(1, 1);
    auto dismiss = new QToolButton;
    dismiss->setIcon(QIcon::fromTheme("window-close"));
    dismiss->setAutoRaise(true);
    dismiss->setToolTip("Hide controls");
    grid->removeWidget(enabled);
    grid->addWidget(enabled, 0, 2);
    grid->addWidget(dismiss, 0, 3);
    QObject::connect(dismiss, &QToolButton::clicked, &panel, &QWidget::hide);
    status->setWordWrap(true);
    status->setMaximumWidth(340);
  } else
    grid->addWidget(sample, 1, 0, 1, 4);
  QTimer debounce;
  debounce.setSingleShot(true);
  auto update = [&] {
    prefs.sync();
    if (enabled->isChecked())
      kwin.call("reconfigureEffect", "grappa");
  };
  QObject::connect(&debounce, &QTimer::timeout, update);
  auto modes = new QComboBox;
  for (const auto &mode : presets)
    modes->addItem(mode.name);
  modes->setPlaceholderText("Custom");
  grid->addWidget(new QLabel("Preset"), 2, 0);
  grid->addWidget(modes, 2, 1, 1, 3);
  std::array<QSlider *, sliders.size()> inputs{};
  auto identify = [&] {
    int index = -1;
    for (int i = 0; i < int(presets.size()); ++i) {
      const auto &p = presets[i];
      if (inputs[0]->value() == p.tone && inputs[1]->value() == p.ink &&
          inputs[2]->value() == p.gray)
        index = i;
    }
    modes->setCurrentIndex(index);
  };
  int row = 3;
  for (auto spec : sliders) {
    auto slider = new QSlider(Qt::Horizontal);
    inputs[row - 3] = slider;
    slider->setRange(0, 100);
    slider->setValue(readSlider(prefs, spec));
    auto value = new QLabel(QString::number(slider->value()));
    value->setMinimumWidth(36);
    grid->addWidget(new QLabel(spec.label), row, 0);
    grid->addWidget(slider, row, 1, 1, 2);
    grid->addWidget(value, row++, 3);
    QObject::connect(slider, &QSlider::valueChanged, [&, value, spec](int n) {
      value->setNum(n);
      prefs.setValue(spec.key, n);
      identify();
      debounce.start(35);
    });
  }
  identify();
  QObject::connect(modes, &QComboBox::activated, [&](int i) {
    const auto &p = presets.at(i);
    inputs[0]->setValue(p.tone);
    inputs[1]->setValue(p.ink);
    inputs[2]->setValue(p.gray);
    identify();
  });
  if (!app.arguments().contains("--demo")) {
    auto startup = new QCheckBox("Enable at sign-in");
    QProcess read;
    read.start("kreadconfig6", {"--file", "kwinrc", "--group", "Plugins",
                                "--key", "grappaEnabled"});
    read.waitForFinished(2000);
    startup->setChecked(read.readAllStandardOutput().trimmed() == "true");
    grid->addWidget(startup, row++, 0, 1, 4);
    QObject::connect(startup, &QCheckBox::clicked, [startup, status](bool on) {
      if (QProcess::execute("kwriteconfig6",
                            {"--file", "kwinrc", "--group", "Plugins", "--key",
                             "grappaEnabled", "--type", "bool",
                             on ? "true" : "false"}) != 0) {
        startup->setChecked(!on);
        status->setText("Could not save the sign-in preference.");
      }
    });
    if (!kwin.property("listOfEffects").toStringList().contains("grappa") &&
        !enabled->isChecked())
      status->setText("Sign out and back in to make Phos available to KWin.");
  }
  grid->addWidget(status, row, 0, 1, 4);
  QObject::connect(enabled, &QCheckBox::clicked, [&](bool on) {
    prefs.sync();
    status->clear();
    if (on) {
      QDBusReply<bool> ok = kwin.call("loadEffect", "grappa");
      if (!ok.isValid() || !ok.value()) {
        enabled->setChecked(false);
        status->setText("KWin could not load Phos. Sign out and back in "
                        "after installation.");
      }
    } else
      kwin.call("unloadEffect", "grappa");
  });
  std::unique_ptr<KStatusNotifierItem> tray;
  if (trayMode) {
    panel.setupTrayPosition();
    tray = std::make_unique<KStatusNotifierItem>("Phos");
    tray->setTitle("Phos");
    tray->setStatus(KStatusNotifierItem::Active);
    tray->setCategory(KStatusNotifierItem::ApplicationStatus);
    tray->setStandardActionsEnabled(false);
    tray->setIconByPixmap(app.windowIcon());
    auto menu = new QMenu;
    menu->addAction("Phos controls", &panel, &PhosPopup::Show);
    auto toggle = menu->addAction("Enable effect", enabled, &QCheckBox::click);
    toggle->setCheckable(true);
    menu->addSeparator();
    menu->addAction("Quit Phos tray", &app, &QApplication::quit);
    tray->setContextMenu(menu);
    auto refresh = [&, toggle] {
      toggle->setChecked(enabled->isChecked());
      QString mode =
          modes->currentIndex() < 0 ? "Custom" : modes->currentText();
      tray->setToolTip(app.windowIcon(), "Phos",
                       enabled->isChecked() ? mode : "Off");
    };
    QObject::connect(enabled, &QCheckBox::toggled, refresh);
    QObject::connect(modes, &QComboBox::currentIndexChanged, refresh);
    refresh();
    QObject::connect(tray.get(), &KStatusNotifierItem::activateRequested,
                     &panel, [&](bool, const QPoint &) {
                       if (panel.isVisible())
                         panel.hide();
                       else
                         panel.Show();
                     });
    QObject::connect(tray.get(),
                     &KStatusNotifierItem::secondaryActivateRequested, enabled,
                     &QCheckBox::click);
  }
  QObject::connect(&app, &QApplication::aboutToQuit, update);
  if (app.arguments().contains("--demo")) {
    panel.showFullScreen();
    if (!enabled->isChecked())
      enabled->click();
  } else if (!background)
    panel.Show();
  if (app.arguments().contains("--test")) {
#ifdef GRAPPA_TEST
    auto patch = new QLabel(&panel);
    patch->setGeometry(0, 0, 40, 40);
    patch->setStyleSheet("background:white;");
    patch->show();
    QTimer::singleShot(560,
                       [patch] { patch->setStyleSheet("background:red;"); });
#endif
    QTimer::singleShot(800, [&] {
      for (int i = 0; i < int(presets.size()); ++i) {
        modes->activated(i);
        if (modes->currentIndex() != i) {
          app.exit(1);
          return;
        }
      }
      auto slider = inputs[0];
      slider->setValue(40);
    });
    QTimer::singleShot(1300, [&] {
      bool active =
          kwin.property("activeEffects").toStringList().contains("grappa");
      if (enabled->isChecked())
        enabled->click();
      app.exit(active && !kwin.property("loadedEffects")
                              .toStringList()
                              .contains("grappa")
                   ? 0
                   : 1);
    });
  }
  return app.exec();
}
