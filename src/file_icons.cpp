#include "file_icons.h"
#include "file_names.h"
#include "theme.h"
#include "utils.h"

namespace {

const QString kSetting = QStringLiteral("Settings/fileIconStyle");
const QString kClassic = QStringLiteral("classic");

struct Kind {
  const char *file;    // icons/files/<style>/<file>.svg
  const char *classic; // icons/fluent/<classic>.svg
  QRgb color;
  int group = 0; // in FileIcons::groups()
};
constexpr Kind kFolder{"folder", nullptr, 0xFFF6B70B};
constexpr Kind kImage{"image", "f_image", 0xFF0E9F8F, 0};
constexpr Kind kVideo{"video", "f_video", 0xFF8E44C9, 1};
constexpr Kind kAudio{"audio", "f_audio", 0xFFE3711B, 2};
constexpr Kind kArchive{"archive", "f_archive", 0xFFB8862B, 5};
constexpr Kind kPdf{"pdf", "f_doc", 0xFFD13438, 3};
constexpr Kind kSheet{"sheet", "f_sheet", 0xFF108A48, 4};
constexpr Kind kSlides{"slides", "f_slides", 0xFFD0522B, 4};
constexpr Kind kDocument{"doc", "f_text", 0xFF2B6CD8, 4};
constexpr Kind kText{"text", "f_text", 0xFF7A8594, 4};
constexpr Kind kCode{"code", "f_code", 0xFF5C6BC0, 6};
constexpr Kind kApp{"app", "f_app", 0xFF3F6FD8, 7};
constexpr Kind kOther{"file", "f_doc", 0xFF8592A3, 8};

const Kind *kindOf(const QString &extension) {
  static const QHash<QString, const Kind *> kinds = [] {
    QHash<QString, const Kind *> m;
    auto add = [&m](std::initializer_list<const char *> extensions, const Kind &kind) {
      for (const char *e : extensions) {
        m.insert(QLatin1String(e), &kind);
      }
    };
    add({"jpg", "jpeg", "png", "gif", "bmp", "webp", "heic", "heif", "tif", "tiff", "svg", "raw",
         "cr2", "nef", "arw", "dng", "ico", "avif"}, kImage);
    add({"mp4", "mkv", "mov", "avi", "wmv", "webm", "m4v", "mpg", "mpeg", "flv", "3gp"},
        kVideo);
    add({"mp3", "flac", "wav", "aac", "ogg", "m4a", "wma", "opus", "aiff"}, kAudio);
    add({"zip", "7z", "rar", "tar", "gz", "bz2", "xz", "zst", "iso", "cab", "tgz"}, kArchive);
    add({"pdf"}, kPdf);
    add({"xls", "xlsx", "xlsm", "csv", "ods", "tsv"}, kSheet);
    add({"ppt", "pptx", "odp", "key"}, kSlides);
    add({"doc", "docx", "odt", "rtf", "pages"}, kDocument);
    add({"txt", "md", "log", "ini", "cfg", "conf", "nfo"}, kText);
    add({"c", "cpp", "h", "hpp", "cs", "py", "js", "ts", "tsx", "jsx", "java", "go", "rs", "rb", "php",
         "html", "css", "json", "xml", "yml", "yaml", "sh", "ps1", "bat", "cmd", "sql", "kt",
         "swift", "lua"}, kCode);
    add({"exe", "msi", "msix", "appx", "apk", "dmg", "deb", "rpm"}, kApp);
    return m;
  }();
  return kinds.value(extension, &kOther);
}

// Lines need more contrast than filled shapes: lighter on black, and a deeper
// gold on white.
QColor lineColor(const Kind &kind) {
  const QColor c = QColor::fromRgb(kind.color);
  if (&kind == &kFolder) {
    return Theme::isDark() ? c : QColor(0xC9, 0x90, 0x00);
  }
  if (!Theme::isDark()) {
    return c;
  }
  auto lighter = [](int v) { return v + (255 - v) / 4; };
  return QColor(lighter(c.red()), lighter(c.green()), lighter(c.blue()));
}

QIcon classicFolder() {
  QIcon icon;
  for (int px : {16, 20, 24, 32, 40, 48, 64, 96, 128, 256}) {
    const QString file = QString(":/folder/folder-%1.png").arg(px);
    icon.addFile(file, QSize(px, px));
    icon.addFile(file, QSize(px, px), QIcon::Selected); // not tinted in a selected row
  }
  return icon;
}

// Drawn once per size by the theme's icons; this only picks the right one.
QIcon drawn(const Kind &kind, const QString &style) {
  static QHash<QString, QIcon> made;
  QIcon &icon = made[style + (Theme::isDark() ? "|d|" : "|l|") + kind.file];
  if (icon.isNull()) {
    if (style != kClassic) {
      icon = Theme::icon(style + '/' + kind.file,
                         style == "line" ? lineColor(kind) : QColor::fromRgb(kind.color));
    } else if (kind.classic) {
      icon = Theme::icon(kind.classic, QColor::fromRgb(kind.color));
    } else {
      icon = classicFolder();
    }
  }
  return icon;
}

// One or more kinds next to each other, in a fixed style or the chosen one.
class FileIconEngine : public QIconEngine {
public:
  explicit FileIconEngine(QList<const Kind *> kinds, const QString &style = QString())
      : mKinds(std::move(kinds)), mStyle(style) {}

  void paint(QPainter *p, const QRect &rect, QIcon::Mode mode, QIcon::State) override {
    const int n = int(mKinds.size());
    const int side = qMin(rect.height(), rect.width() / n);
    const int gap = n > 1 ? (rect.width() - n * side) / (n - 1) : 0;
    int x = n > 1 ? rect.x() : rect.x() + (rect.width() - side) / 2;
    const int y = rect.y() + (rect.height() - side) / 2;
    for (const Kind *kind : std::as_const(mKinds)) {
      drawn(*kind, mStyle.isEmpty() ? FileIcons::style() : mStyle)
          .paint(p, QRect(x, y, side, side), Qt::AlignCenter, mode);
      x += side + gap;
    }
  }
  QPixmap pixmap(const QSize &size, QIcon::Mode mode, QIcon::State state) override {
    return scaledPixmap(size, mode, state, 1.0);
  }
  QPixmap scaledPixmap(const QSize &size, QIcon::Mode mode, QIcon::State state,
                       qreal scale) override {
    if (mKinds.size() == 1) { // from the pixmap cache, without a copy
      return drawn(*mKinds.first(), mStyle.isEmpty() ? FileIcons::style() : mStyle)
          .pixmap(size, scale, mode, state);
    }
    QPixmap pm(size * scale);
    pm.setDevicePixelRatio(scale);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paint(&p, QRect(QPoint(0, 0), size), mode, state);
    return pm;
  }
  QIconEngine *clone() const override { return new FileIconEngine(mKinds, mStyle); }
  QString key() const override { return "file"; }

private:
  QList<const Kind *> mKinds;
  QString mStyle;
};

QString &chosen() {
  static QString id;
  return id;
}

QString known(const QString &id) {
  const QList<FileIcons::Style> all = FileIcons::styles();
  for (const FileIcons::Style &s : all) {
    if (s.id == id) {
      return id;
    }
  }
  return all.first().id;
}

} // namespace

namespace FileIcons {

QList<Style> styles() {
  return {{"colour", QCoreApplication::translate("FileIcons", "Colour")},
          {"labels", QCoreApplication::translate("FileIcons", "Labels")},
          {"flat", QCoreApplication::translate("FileIcons", "Flat")},
          {"line", QCoreApplication::translate("FileIcons", "Line")},
          {kClassic, QCoreApplication::translate("FileIcons", "Classic")}};
}

QString style() {
  if (chosen().isEmpty()) {
    chosen() = known(GetSettings()->value(kSetting).toString());
  }
  return chosen();
}

void setStyle(const QString &id) {
  chosen() = known(id);
  GetSettings()->setValue(kSetting, chosen());
}

QIcon icon(const QString &fileName, bool isFolder) {
  static QHash<const Kind *, QIcon> made;
  const Kind *kind = isFolder ? &kFolder : kindOf(fileExtension(fileName).toLower());
  QIcon &icon = made[kind];
  if (icon.isNull()) {
    icon = QIcon(new FileIconEngine({kind}));
  }
  return icon;
}

QList<Group> groups() {
  auto named = [](const char *name, const Kind &kind) {
    return Group{QCoreApplication::translate("FileIcons", name), QColor::fromRgb(kind.color)};
  };
  return {named(QT_TRANSLATE_NOOP("FileIcons", "Photos"), kImage),
          named(QT_TRANSLATE_NOOP("FileIcons", "Videos"), kVideo),
          named(QT_TRANSLATE_NOOP("FileIcons", "Music"), kAudio),
          named(QT_TRANSLATE_NOOP("FileIcons", "PDFs"), kPdf),
          named(QT_TRANSLATE_NOOP("FileIcons", "Docs"), kDocument),
          named(QT_TRANSLATE_NOOP("FileIcons", "Archives"), kArchive),
          named(QT_TRANSLATE_NOOP("FileIcons", "Code"), kCode),
          named(QT_TRANSLATE_NOOP("FileIcons", "Apps"), kApp),
          named(QT_TRANSLATE_NOOP("FileIcons", "Other"), kOther)};
}

int groupOf(const QString &fileName) { return kindOf(fileExtension(fileName).toLower())->group; }

QIcon preview(const QString &styleId) {
  return QIcon(new FileIconEngine({&kFolder, &kImage, &kPdf}, known(styleId)));
}

} // namespace FileIcons
