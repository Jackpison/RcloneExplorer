#include "motion.h"
#include "theme.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
constexpr int kEnterMs = 150;
constexpr int kWheelMs = 180;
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

class WheelGlide : public QObject {
public:
  WheelGlide(QAbstractScrollArea *area, QWidget *page)
      : QObject(area), mPage(page), mBar(area->verticalScrollBar()) {
    area->viewport()->installEventFilter(this);
    if (page) {
      page->installEventFilter(this);
    }
    mAnim.setDuration(kWheelMs);
    mAnim.setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(&mAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
      mBar->setValue(mLast = v.toInt());
    });
  }

protected:
  bool eventFilter(QObject *on, QEvent *e) override {
    if (e->type() != QEvent::Wheel || mPassing) {
      return false;
    }
    auto *we = static_cast<QWheelEvent *>(e);
    const int turn = we->angleDelta().y();
    if (turn == 0 || turn % 120 != 0 || !we->pixelDelta().isNull() ||
        we->modifiers() != Qt::NoModifier || mBar->minimum() == mBar->maximum() ||
        !Motion::wanted()) {
      mAnim.stop();
      if (on == mPage) {
        // comes back here when the bar is at its end
        const QScopedValueRollback<bool> passing(mPassing, true);
        QCoreApplication::sendEvent(mBar, e);
      }
      return false;
    }
    // turning on goes further from where the last turn was heading, unless
    // the bar was moved meanwhile
    const bool gliding = mAnim.state() == QAbstractAnimation::Running && mBar->value() == mLast;
    const int from = mBar->value();
    const int step = mBar->singleStep() * QApplication::wheelScrollLines() * turn / 120;
    const int target = qBound(mBar->minimum(), (gliding ? mTarget : from) - step, mBar->maximum());
    e->accept();
    if (target == from) {
      return true;
    }
    mAnim.stop();
    mTarget = target;
    mLast = from;
    mAnim.setStartValue(from);
    mAnim.setEndValue(target);
    mAnim.start();
    return true;
  }

private:
  QWidget *mPage;
  QScrollBar *mBar;
  bool mPassing = false;
  QVariantAnimation mAnim;
  int mTarget = 0;
  int mLast = 0;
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

void smoothWheel(QAbstractScrollArea *area, QWidget *page) { new WheelGlide(area, page); }

} // namespace Motion
