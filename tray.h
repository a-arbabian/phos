#pragma once
#include <KStatusNotifierItem>
#include <LayerShellQt/Window>
#include <QApplication>
#include <QDBusConnection>
#include <QMenu>
#include <QTimer>
#include <QWindow>

class PhosPopup : public QWidget {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "local.Phos.Controls")
public:
  using QWidget::QWidget;
  void setupTrayPosition() {
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_NativeWindow);
    winId();
    if (qApp->platformName().startsWith("wayland")) {
      using Layer = LayerShellQt::Window;
      auto layer = Layer::get(windowHandle());
      layer->setScope("phos");
      layer->setLayer(Layer::LayerTop);
      layer->setAnchors(Layer::Anchors(Layer::AnchorBottom) |
                        Layer::AnchorRight);
      layer->setExclusiveZone(0);
      layer->setMargins(QMargins(0, 0, 12, 12));
      layer->setKeyboardInteractivity(Layer::KeyboardInteractivityOnDemand);
    }
    connect(qApp, &QApplication::applicationStateChanged, this,
            [this](Qt::ApplicationState state) {
              if (state != Qt::ApplicationActive && isVisible()) {
                QTimer::singleShot(100, this, [this] {
                  if (qApp->applicationState() != Qt::ApplicationActive &&
                      !qApp->activePopupWidget())
                    hide();
                });
              }
            });
  }
public slots:
  Q_SCRIPTABLE void Show() {
    adjustSize();
    show();
    if (windowHandle())
      windowHandle()->requestActivate();
  }
  Q_SCRIPTABLE bool Visible() const { return isVisible(); }
};
