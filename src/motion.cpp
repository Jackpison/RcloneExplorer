#include "motion.h"
#include "theme.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
constexpr int kEnterMs = 150;
constexpr qreal kRise = 10; // pixels

const QString kOverlay = QStringLiteral("MotionOverlay");

// Covers the page while its picture fades in; the page below is not repainted.
class EnterOverlay : public QWidget {
public:
  EnterOverlay(QWidget *page, const QPixmap &picture, const QColor &ground)
      : QWidget(page), mPicture(picture), mGround(ground) {
    setObjectName(kOverlay);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setGeometry(page->rect());
    page->installEventFilter(this);
    auto *anim = new QVariantAnimation(this);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setDuration(kEnterMs);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
      mDone = v.toReal();
      update();
    });
    QObject::connect(anim, &QVariantAnimation::finished, this, [this]() { end(); });
    anim->start();
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.fillRect(rect(), mGround);
    p.setOpacity(mDone);
    p.drawPixmap(QPointF(0, qRound(kRise * (1 - mDone))), mPicture);
  }

  // a page that is used, resized or left while it comes in is simply there
  bool eventFilter(QObject *, QEvent *e) override {
    switch (e->type()) {
    case QEvent::Resize:
    case QEvent::Hide:
    case QEvent::Wheel:
    case QEvent::KeyPress:
    case QEvent::MouseButtonPress:
      end();
      break;
    default:
      break;
    }
    return false;
  }

private:
  void end() {
    hide();
    deleteLater();
  }

  QPixmap mPicture;
  QColor mGround;
  qreal mDone = 0;
};
} // namespace

namespace Motion {

bool wanted() {
#ifdef Q_OS_WIN
  // Settings, Accessibility, Visual effects, "Animation effects"
  BOOL on = TRUE;
  if (GetSystemMetrics(SM_REMOTESESSION) ||
      (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0) && !on)) {
    return false;
  }
#endif
  return !qEnvironmentVariableIsSet("RCLONE_EXPLORER_NO_ANIMATIONS");
}

void enter(QWidget *page, const char *groundColor) {
  if (!page || !page->isVisible() || page->window()->isMinimized() || page->size().isEmpty() ||
      !wanted()) {
    return;
  }
  delete page->findChild<QWidget *>(kOverlay, Qt::FindDirectChildrenOnly);
  const QColor ground = Theme::color(groundColor);
  QPixmap picture(page->size() * page->devicePixelRatioF());
  picture.setDevicePixelRatio(page->devicePixelRatioF());
  picture.fill(ground);
  page->render(&picture, QPoint(), QRegion(), QWidget::DrawWindowBackground | QWidget::DrawChildren);
  auto *overlay = new EnterOverlay(page, picture, ground);
  overlay->show();
  overlay->raise();
}

void animate(QStackedWidget *stack, const char *ground) {
  // once the new page has been laid out
  QObject::connect(stack, &QStackedWidget::currentChanged, stack,
                   [stack, ground]() { enter(stack->currentWidget(), ground); }, Qt::QueuedConnection);
}

} // namespace Motion
