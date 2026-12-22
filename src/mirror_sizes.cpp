#include "mirror_sizes.h"
#include "mirror_tools.h"
#include "utils.h"

namespace {
constexpr int kAtOnce = 2; // rclone processes
constexpr qint64 kFreshSeconds = 3600, kKeepSeconds = 30 * 24 * 3600;

const QString kGroup = QStringLiteral("MirrorSizes/");

QString settingOf(const QString &key) {
  return kGroup + QString::fromLatin1(
                      QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
}

void remember(const QString &key, const MirrorSizes::Size &s) {
  GetSettings()->setValue(settingOf(key), QStringList{QString::number(s.files), QString::number(s.bytes),
                                                      QString::number(QDateTime::currentSecsSinceEpoch())});
}

std::optional<MirrorSizes::Size> recall(const QString &key, bool *fresh) {
  const QStringList l = GetSettings()->value(settingOf(key)).toStringList();
  if (l.size() != 3) {
    return {};
  }
  bool files = false, bytes = false;
  const MirrorSizes::Size s{MirrorSizes::Size::Ready, l[0].toLongLong(&files), l[1].toLongLong(&bytes)};
  const qint64 age = QDateTime::currentSecsSinceEpoch() - l[2].toLongLong();
  if (!files || !bytes || s.files < 0 || s.bytes < 0 || age < 0 || age > kKeepSeconds) {
    return {};
  }
  *fresh = age <= kFreshSeconds;
  return s;
}
} // namespace

QString MirrorSizes::keyOf(const QString &folder, const QStringList &filters) {
  return folder + "|" + filters.join(' ');
}

MirrorSizes::Size MirrorSizes::want(const QString &folder, const QStringList &filters) {
  const QString key = keyOf(folder, filters);
  if (const auto it = mSizes.constFind(key); it != mSizes.cend()) {
    return it.value();
  }
  bool fresh = false;
  const Size known = recall(key, &fresh).value_or(Size());
  mSizes.insert(key, known);
  if (!fresh) {
    mQueue.append({key, QStringList{"size", "--json", folder} + filters});
    pump();
  }
  return known;
}

void MirrorSizes::pump() {
  while (!mPaused && mCounting.size() < kAtOnce && !mQueue.isEmpty()) {
    const Job job = mQueue.takeFirst();
    mCounting.insert(job.key);
    MirrorUtil::runRclone(this, job.args, [this, key = job.key](int code, const QByteArray &out, const QString &err) {
      mCounting.remove(key);
      Size s;
      if (code == 0) {
        const QJsonObject o = QJsonDocument::fromJson(out).object();
        s = {Size::Ready, o.value("count").toInteger(), o.value("bytes").toInteger()};
        remember(key, s);
      } else {
        s.state = err.contains("not found", Qt::CaseInsensitive) ? Size::Missing : Size::Failed;
      }
      if (mAgain.remove(key)) {
        mSizes.remove(key); // that count is old already
        GetSettings()->remove(settingOf(key));
      } else {
        mSizes.insert(key, s);
      }
      pump();
      emit changed();
    });
  }
}

void MirrorSizes::forget(const QString &folder) {
  mQueue.removeIf([&folder](const Job &j) { return j.key.startsWith(folder + "|"); });
  mSizes.removeIf([this, &folder](const QHash<QString, Size>::iterator &it) {
    if (!it.key().startsWith(folder + "|")) {
      return false;
    }
    if (mCounting.contains(it.key())) {
      mAgain.insert(it.key());
      return false;
    }
    GetSettings()->remove(settingOf(it.key()));
    return true;
  });
}

void MirrorSizes::forgetAll() {
  mQueue.clear();
  for (const QString &key : std::as_const(mCounting)) {
    mAgain.insert(key);
  }
  mSizes.removeIf([this](const QHash<QString, Size>::iterator &it) { return !mCounting.contains(it.key()); });
  GetSettings()->remove(kGroup.chopped(1));
}

void MirrorSizes::pause(bool on) {
  mPaused = on;
  pump();
}

QString MirrorSizes::text(const Size &s) {
  switch (s.state) {
  case Size::Loading:
    return tr("counting…");
  case Size::Missing:
    return tr("not created yet");
  case Size::Failed:
    return tr("size unavailable");
  case Size::Ready:
    break;
  }
  return MirrorUtil::niceSize(s.bytes) + " · " + MirrorUtil::countText(s.files);
}
