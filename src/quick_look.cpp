#include "quick_look.h"
#include "thumbnails.h"
#include "theme.h"
#include "rclone_commands.h"
#include "utils.h"

#include <mutex>

namespace {
struct AppLifetime {
  std::mutex mutex;
  bool alive = true;
};

std::shared_ptr<AppLifetime> quickLookLifetime() {
  static auto state = []() {
    auto s = std::make_shared<AppLifetime>();
    qAddPostRoutine([]() {
      auto &st = *quickLookLifetime();
      std::lock_guard<std::mutex> lock(st.mutex);
      st.alive = false;
    });
    return s;
  }();
  return state;
}
} // namespace

QuickLook::Kind QuickLook::kind(const QString &name) {
  if (Thumbnails::canPreview(name)) {
    return Image;
  }
  static const QStringList text{"txt", "md", "log", "csv", "tsv", "json", "xml", "ini",
                                "conf", "cfg", "yaml", "yml", "toml", "srt", "vtt", "nfo",
                                "sh", "bat", "cmd", "ps1", "py", "js", "ts", "c", "h",
                                "cpp", "hpp", "cs", "java", "go", "rs", "rb", "php", "css",
                                "html", "htm", "sql", "tex", "rtf"};
  return text.contains(QFileInfo(name).suffix().toLower()) ? Text : None;
}

QuickLook::QuickLook(const QString &spec, const QString &name, quint64 size, QWidget *parent)
    : QDialog(parent) {
  setAttribute(Qt::WA_DeleteOnClose);
  setWindowTitle(name);
  resize(900, 640);
  auto *v = new QVBoxLayout(this);

  mStack = new QStackedWidget;
  mMessage = new QLabel;
  mMessage->setAlignment(Qt::AlignCenter);
  Theme::showOutsideText(mMessage);
  mMessage->setProperty("secondary", true);
  mPicture = new QLabel;
  mPicture->setAlignment(Qt::AlignCenter);
  mPicture->setMinimumSize(1, 1);
  mPicture->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
  mText = new QPlainTextEdit;
  mText->setReadOnly(true);
  mText->setLineWrapMode(QPlainTextEdit::WidgetWidth);
  mText->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  mStack->addWidget(mMessage);
  mStack->addWidget(mPicture);
  mStack->addWidget(mText);
  v->addWidget(mStack, 1);

  auto *bottom = new QHBoxLayout;
  mNote = new QLabel;
  mNote->setProperty("secondary", true);
  mNote->setTextFormat(Qt::PlainText);
  bottom->addWidget(mNote, 1);
  auto *open = new QPushButton(Theme::icon("open"), tr("Open"));
  open->setToolTip(tr("Download it and open it in its usual app"));
  auto *closeButton = new QPushButton(tr("Close"));
  closeButton->setDefault(true);
  bottom->addWidget(open);
  bottom->addWidget(closeButton);
  v->addLayout(bottom);
  QObject::connect(closeButton, &QPushButton::clicked, this, &QDialog::close);
  QObject::connect(open, &QPushButton::clicked, this, [this]() {
    if (mProcess && mProcess->state() != QProcess::NotRunning) {
      mProcess->disconnect(this);
      mProcess->kill();
    }
    hide();
    QPointer<QuickLook> self(this);
    emit openRequested();
    if (self) {
      self->close();
    }
  });
  // the space bar closes it again, as it opened it (the text box would
  // otherwise take the key, and a focused button would be pressed by it)
  open->setFocusPolicy(Qt::NoFocus);
  closeButton->setFocusPolicy(Qt::NoFocus);
  mText->installEventFilter(this);

  const Kind k = kind(name);
  if (k == None) {
    showMessage(tr("There is no preview for this kind of file. Open it instead."));
    return;
  }
  if (k == Image && size > quint64(Thumbnails::kMaxBytes)) {
    showMessage(tr("This photo is too large to preview. Open it instead."));
    return;
  }
  showMessage(tr("Loading preview…"));

  const qint64 limit = k == Image ? Thumbnails::kMaxBytes : kTextBytes;
  mProcess = new QProcess(this);
  UseRclonePassword(mProcess);
  auto data = std::make_shared<QByteArray>();
  QObject::connect(mProcess, &QProcess::readyReadStandardOutput, this, [this, data, limit]() {
    data->append(mProcess->readAllStandardOutput());
    if (data->size() > limit) {
      mProcess->kill(); // more than it said, or more than a quick look needs
    }
  });
  QObject::connect(
      mProcess, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
      [this, data, k, limit, size](int code, QProcess::ExitStatus st) {
        const bool cut = data->size() >= limit;
        if ((code != 0 || st != QProcess::NormalExit) && !(k == Text && cut)) {
          showMessage(tr("The file could not be read."));
          return;
        }
        if (k == Text) {
          QByteArray bytes = data->left(limit);
          mText->setPlainText(QString::fromUtf8(bytes)); // plain text, never rich text
          mStack->setCurrentWidget(mText);
          if (cut || quint64(bytes.size()) < size) {
            mNote->setText(tr("Showing the first %1. Open it to see all of it.")
                               .arg(QLocale().formattedDataSize(bytes.size(), 0)));
          }
          return;
        }
        const QByteArray bytes = *data;
        const auto life = quickLookLifetime();
        QPointer<QuickLook> self(this);
        QThreadPool::globalInstance()->start([life, self, bytes]() {
          const QImage img = Thumbnails::decode(bytes, 2560); // safe formats, memory-limited
          std::lock_guard<std::mutex> lock(life->mutex);
          if (!life->alive || !qApp) {
            return;
          }
          QMetaObject::invokeMethod(qApp, [self, img]() {
            if (self) {
              self->showImage(img);
            }
          }, Qt::QueuedConnection);
        });
      });
  QObject::connect(mProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
    if (e == QProcess::FailedToStart) {
      showMessage(tr("rclone could not be started."));
    }
  });
  mProcess->setProcessChannelMode(QProcess::SeparateChannels);
  mProcess->setStandardErrorFile(QProcess::nullDevice());
  QStringList options{"--ask-password=false"};
  if (k == Text) {
    options << "--count" << QString::number(limit);
  }
  mProcess->start(GetRclone(),
                  GetRcloneConf() + GetDriveSharedWithMe() + RcloneCommands::cat(spec, options),
                  QIODevice::ReadOnly);
}

QuickLook::~QuickLook() {
  if (mProcess && mProcess->state() != QProcess::NotRunning) {
    mProcess->disconnect(this);
    mProcess->kill();
    mProcess->waitForFinished(1000);
  }
}

void QuickLook::showMessage(const QString &text) {
  mMessage->setText(text);
  mStack->setCurrentWidget(mMessage);
}

void QuickLook::showImage(const QImage &image) {
  if (image.isNull()) {
    showMessage(tr("This picture could not be shown. Open it instead."));
    return;
  }
  mImage = image;
  mStack->setCurrentWidget(mPicture);
  fitImage();
}

void QuickLook::fitImage() {
  if (mImage.isNull()) {
    return;
  }
  const qreal dpr = devicePixelRatioF();
  QSize box = mPicture->size() * dpr;
  QImage shown = mImage;
  if (shown.width() > box.width() || shown.height() > box.height()) {
    shown = shown.scaled(box, Qt::KeepAspectRatio, Qt::SmoothTransformation);
  }
  QPixmap pm = QPixmap::fromImage(shown);
  pm.setDevicePixelRatio(dpr);
  mPicture->setPixmap(pm);
}

bool QuickLook::eventFilter(QObject *watched, QEvent *event) {
  if (event->type() == QEvent::KeyPress &&
      static_cast<QKeyEvent *>(event)->key() == Qt::Key_Space &&
      static_cast<QKeyEvent *>(event)->modifiers() == Qt::NoModifier) {
    close();
    return true;
  }
  return QDialog::eventFilter(watched, event);
}

void QuickLook::keyPressEvent(QKeyEvent *event) {
  if (event->key() == Qt::Key_Space && event->modifiers() == Qt::NoModifier) {
    close();
    return;
  }
  QDialog::keyPressEvent(event);
}

void QuickLook::resizeEvent(QResizeEvent *event) {
  QDialog::resizeEvent(event);
  fitImage();
}
