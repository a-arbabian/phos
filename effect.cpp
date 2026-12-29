#include "settings.h"
#ifdef GRAPPA_TEST
#include <QElapsedTimer>
#endif
#include <QFile>
#include <QImage>
#include <core/rendertarget.h>
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <opengl/glframebuffer.h>
#include <opengl/glshader.h>
#include <opengl/glshadermanager.h>
#include <opengl/gltexture.h>
#include <random>

namespace KWin {
// Generate one seamless, static tile. Neighbouring samples form short fibers.
// A fixed seed keeps the paper still across repaints and reloads.
static QImage paperTile() {
  constexpr int side = 512;
  QImage noise(side, side, QImage::Format_Grayscale8);
  std::mt19937 rng(0x50484f53);
  for (int y = 0; y < side; ++y) {
    auto line = noise.scanLine(y);
    for (int x = 0; x < side; ++x)
      line[x] = rng() >> 24;
  }
  auto sample = [&](int x, int y) {
    return int(noise.constScanLine(y & (side - 1))[x & (side - 1)]) - 128;
  };
  QImage tile(side, side, QImage::Format_ARGB32_Premultiplied);
  for (int y = 0; y < side; ++y) {
    auto line = reinterpret_cast<QRgb *>(tile.scanLine(y));
    for (int x = 0; x < side; ++x) {
      int fiber = sample(x - 2, y) + sample(x - 1, y) + sample(x + 1, y) +
                  sample(x + 2, y);
      int tone = 160 + sample(x, y) / 4 + fiber / 12;
      int alpha = 70 + sample(x, y + 1) / 8 + sample(x, y - 1) / 8;
      line[x] = qPremultiply(qRgba(tone, tone, tone, alpha));
    }
  }
  return tile;
}

class Grappa : public Effect {
  Q_OBJECT
public:
  Grappa() { reconfigure(ReconfigureAll); }
  ~Grappa() override {
    effects->makeOpenGLContextCurrent();
    effects->addRepaintFull();
  }
  void reconfigure(ReconfigureFlags) override {
    QSettings prefs("grappa", "paper");
    auto get = [&](int i) { return readSlider(prefs, sliders[i]) / 100.f; };
    controls = {get(0), get(2), get(3), get(4)};
    ink = get(1) * .45f;
    effects->addRepaintFull();
  }
  bool isActive() const override { return !controls.isNull() || ink > 0; }
  bool blocksDirectScanout() const override { return isActive(); }
  bool paintScreen(const RenderTarget &, const RenderViewport &, int,
                   const Region &, LogicalOutput *) override;

private:
  std::unique_ptr<GLShader> shader;
  std::unique_ptr<GLTexture> frame, grain;
  std::unique_ptr<GLFramebuffer> copy;
  QVector4D controls;
  float ink = 0;
};
KWIN_EFFECT_FACTORY_SUPPORTED(Grappa, "metadata.json",
                              return effects->isOpenGLCompositing();)
} // namespace KWin
#include "effect.moc"

namespace KWin {
bool Grappa::paintScreen(const RenderTarget &target,
                         const RenderViewport &viewport, int mask,
                         const Region &region, LogicalOutput *screen) {
  const bool painted =
      effects->paintScreen(target, viewport, mask, region, screen);
  const auto tf = target.colorDescription()->transferFunction().type;
  if (!target.framebuffer() ||
      (tf != TransferFunction::sRGB && tf != TransferFunction::gamma22))
    return painted;
  // Keep disjoint damage separate. Pixels between the rectangles may already
  // contain the previous filtered frame and must never be filtered again.
  const auto damage = target.transform().map(
      region.intersected(Rect(QPoint(), target.transformedSize())),
      target.transformedSize());
  if (damage.isEmpty())
    return painted;
  if (!shader) {
    QFile file(":/paper.frag");
    if (!file.open(QIODevice::ReadOnly))
      return painted;
    shader = ShaderManager::instance()->generateCustomShader(
        ShaderTrait::MapTexture, {}, file.readAll());
    if (!shader)
      return painted;
    grain = GLTexture::upload(paperTile());
    if (grain) {
      grain->setWrapMode(GL_REPEAT);
      grain->setFilter(GL_NEAREST);
    }
  }
  if (!frame || frame->size() != target.size()) {
    copy.reset();
    frame = GLTexture::allocate(GL_RGB10_A2, target.size());
    if (!frame)
      return painted;
    frame->setFilter(GL_NEAREST);
    copy = std::make_unique<GLFramebuffer>(frame.get());
  }
  if (!copy->valid())
    return painted;
  // A single read/draw binding pair per frame, even for fragmented damage.
  const int height = target.size().height();
#ifdef GRAPPA_TEST
  glFinish();
  QElapsedTimer timer;
  timer.start();
#endif
  const GLboolean clipped = glIsEnabled(GL_SCISSOR_TEST);
  GLint oldBox[4];
  if (clipped) {
    glGetIntegerv(GL_SCISSOR_BOX, oldBox);
    glDisable(GL_SCISSOR_TEST);
  }
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, copy->handle());
  for (const auto &r : damage.rects()) {
    const int y = height - r.bottom();
    glBlitFramebuffer(r.left(), y, r.right(), y + r.height(), r.left(), y,
                      r.right(), y + r.height(), GL_COLOR_BUFFER_BIT,
                      GL_NEAREST);
  }
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target.framebuffer()->handle());
  ShaderBinder binder(shader.get());
  QMatrix4x4 projection;
  projection.ortho(0.f, float(target.size().width()), 0.f,
                   float(target.size().height()), -1.f, 1.f);
  shader->setUniform("modelViewProjectionMatrix", projection);
  auto active = controls;
  if (!grain)
    active.setZ(0);
  shader->setUniform("settings", active);
  shader->setUniform("ink", ink);
  shader->setUniform("sourceFrame", 0);
  shader->setUniform("fiber", 1);
  if (grain) {
    glActiveTexture(GL_TEXTURE1);
    grain->bind();
  }
  glActiveTexture(GL_TEXTURE0);
  frame->bind();
  glEnable(GL_SCISSOR_TEST);
  for (const auto &r : damage.rects()) {
    glScissor(r.x(), height - r.bottom(), r.width(), r.height());
    frame->render(target.size());
  }
  if (clipped)
    glScissor(oldBox[0], oldBox[1], oldBox[2], oldBox[3]);
  else
    glDisable(GL_SCISSOR_TEST);
#ifdef GRAPPA_TEST
  glFinish();
  auto elapsed = timer.nsecsElapsed();
  unsigned char rgba[4]{};
  const int y =
      target.transform().kind() == OutputTransform::FlipY ? 16 : height - 17;
  glReadPixels(16, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
  fprintf(stderr, "us=%lld pixel=%d,%d,%d ", (long long)elapsed / 1000, rgba[0],
          rgba[1], rgba[2]);
  qint64 pixels = 0;
  for (const auto &r : damage.rects())
    pixels += r.width() * r.height();
  fprintf(stderr, "damage=%lld/%d transform=%d error=%x tone=%.2f\n",
          (long long)pixels, height * target.size().width(),
          int(target.transform().kind()), glGetError(), controls.x());
#endif
  frame->unbind();
  if (grain) {
    glActiveTexture(GL_TEXTURE1);
    grain->unbind();
    glActiveTexture(GL_TEXTURE0);
  }
  return painted;
}
} // namespace KWin
