#include "list_of_job_options.h"
#include <QDataStream>
#include <qdir.h>
#include <qlogging.h>
#include <qstandardpaths.h>
#include <utils.h>
#include "data_store.h"

static QDataStream &operator>>(QDataStream &dataStream, JobOptions &jo);
static QDataStream &operator<<(QDataStream &dataStream, JobOptions &jo);
static QDataStream &operator>>(QDataStream &in, JobOptions::Operation &e);
static QDataStream &operator>>(QDataStream &in, JobOptions::SyncTiming &e);
static QDataStream &operator>>(QDataStream &in, JobOptions::CompareOption &e);
static QDataStream &operator>>(QDataStream &in, JobOptions::JobType &e);

ListOfJobOptions *ListOfJobOptions::SavedJobOptions = nullptr;
const QString ListOfJobOptions::persistenceFileName = "tasks.bin";

ListOfJobOptions::ListOfJobOptions() {}

ListOfJobOptions *ListOfJobOptions::getInstance() {
  if (SavedJobOptions == nullptr) {
    SavedJobOptions = new ListOfJobOptions();
    RestoreFromUserData(*SavedJobOptions);
  }
  return SavedJobOptions;
}

bool ListOfJobOptions::Persist(JobOptions *jo) {
  bool isNew = !this->tasks.contains(jo);
  if (isNew)
    this->tasks.append(jo);
  else {
    //    int ix = tasks.indexOf(jo);
    //    JobOptions *old = tasks[ix];
  }
  PersistToUserData();
  return isNew;
}

bool ListOfJobOptions::Forget(JobOptions *jo) {
  bool isKnown = this->tasks.contains(jo);
  if (!isKnown)
    return false;
  int ix = tasks.indexOf(jo);
  tasks.removeAt(ix);
  PersistToUserData();
  return isKnown;
}

QString ListOfJobOptions::persistencePath() {
  return QDir(DataStore::folder()).filePath(persistenceFileName); // see data_store.h
}

namespace {

// The tasks in `data`. False if it is damaged (cut off by a crash, for
// example): `out` then holds the tasks before the damage.
bool readTasks(const QByteArray &data, QList<JobOptions *> *out) {
  QDataStream in(data);
  in.setVersion(QDataStream::Qt_5_2);
  while (!in.atEnd()) {
    auto *jo = new JobOptions();
    bool ok = true;
    try {
      in >> *jo;
    } catch (SerializationException &) {
      ok = false;
    }
    if (!ok || in.status() != QDataStream::Ok) {
      delete jo;
      return false;
    }
    out->append(jo);
  }
  return true;
}

} // namespace

bool ListOfJobOptions::RestoreFromUserData(ListOfJobOptions &dataIn) {
  const QString path = persistencePath();
  constexpr qint64 kMaxFileSize = 32 * 1024 * 1024;
  // a complete copy left beside the file by an interrupted save is the newest
  QFile pending(PendingSaveFile(path));
  if (pending.open(QIODevice::ReadOnly)) {
    const QByteArray bytes = pending.read(kMaxFileSize + 1);
    if (bytes.size() <= kMaxFileSize) {
      QList<JobOptions *> tasks;
      if (readTasks(bytes, &tasks)) {
        dataIn.tasks = tasks;
        return true;
      }
      qDeleteAll(tasks);
    }
  }
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly)) {
    return false;
  }
  const QByteArray bytes = f.read(kMaxFileSize + 1);
  if (bytes.size() > kMaxFileSize) {
    return false;
  }
  QList<JobOptions *> tasks;
  const bool ok = readTasks(bytes, &tasks);
  dataIn.tasks = tasks; // a damaged file: at least the tasks before the damage
  if (!ok) {
    // kept, as the next save writes over it; don't delete an earlier backup until copy succeeds
    const QString copy = path + ".damaged";
    const QString tmp = copy + ".tmp";
    QFile::remove(tmp);
    if (QFile::copy(path, tmp)) {
      QFile::remove(copy);
      QFile::rename(tmp, copy);
    }
  }
  return ok;
}

bool ListOfJobOptions::readFile(const QString &path, QList<JobOptions *> *out) {
  const QByteArray data = DataStore::readDataFile(path);
  return !data.isEmpty() && readTasks(data, out);
}

QString ListOfJobOptions::fileIn(const QString &dir) {
  return QDir(dir).filePath(persistenceFileName);
}

int ListOfJobOptions::importTasks(QList<JobOptions *> incoming) {
  int added = 0;
  QSet<QUuid> seen;
  for (const JobOptions *t : std::as_const(tasks)) {
    seen.insert(t->uniqueId);
  }
  for (JobOptions *jo : incoming) {
    if (jo->uniqueId.isNull() || seen.contains(jo->uniqueId)) {
      delete jo;
    } else {
      seen.insert(jo->uniqueId);
      tasks.append(jo);
      ++added;
    }
  }
  if (added > 0) {
    PersistToUserData();
  }
  return added;
}

bool ListOfJobOptions::PersistToUserData() {
  QByteArray data;
  {
    QDataStream outstream(&data, QIODevice::WriteOnly);
    outstream.setVersion(QDataStream::Qt_5_2);
    for (JobOptions *it : tasks) {
      outstream << *it;
    }
  }
  const bool saved = WriteFileSafely(persistencePath(), data); // see utils.h
  emit tasksListUpdated();
  if (!saved) {
    emit saveFailed(persistencePath());
  }
  return saved;
}

QDataStream &operator<<(QDataStream &stream, JobOptions &jo) {
  stream << jo.myName() << JobOptions::classVersion << jo.description
         << jo.jobType << jo.operation << /* jo.dryRun <<*/ jo.sync
         << jo.syncTiming << jo.skipNewer << jo.skipExisting << jo.compare
         << jo.compareOption << jo.verbose << jo.sameFilesystem
         << jo.dontUpdateModified << jo.transfers << jo.checkers << jo.bandwidth
         << jo.minSize << jo.minAge << jo.maxAge << jo.maxDepth
         << jo.connectTimeout << jo.idleTimeout << jo.retries
         << jo.lowLevelRetries << jo.deleteExcluded << jo.excluded << jo.extra
         << jo.DriveSharedWithMe << jo.source << jo.dest << jo.isFolder
         << jo.uniqueId;

  return stream;
}

QDataStream &operator>>(QDataStream &stream, JobOptions &jo) {
  QString actualName;
  qint32 actualVersion = 0;

  stream >> actualName;
  if (stream.status() != QDataStream::Ok ||
      QString::compare(actualName, jo.myName()) != 0)
    throw SerializationException("incorrect class");

  stream >> actualVersion;
  if (stream.status() != QDataStream::Ok || actualVersion < 1 ||
      actualVersion > JobOptions::classVersion)
    throw SerializationException("stored version is invalid");

  stream >> jo.description >> jo.jobType >> jo.operation >>
      /* jo.dryRun >> */ jo.sync >> jo.syncTiming >> jo.skipNewer >>
      jo.skipExisting >> jo.compare >> jo.compareOption >> jo.verbose >>
      jo.sameFilesystem >> jo.dontUpdateModified >> jo.transfers >>
      jo.checkers >> jo.bandwidth >> jo.minSize >> jo.minAge >> jo.maxAge >>
      jo.maxDepth >> jo.connectTimeout >> jo.idleTimeout >> jo.retries >>
      jo.lowLevelRetries >> jo.deleteExcluded >> jo.excluded >> jo.extra >>
      jo.DriveSharedWithMe >> jo.source >> jo.dest;

  // as fields are added in later revisions, check actualVersion here and
  // conditionally extract any new fields iff they are expected based on the
  // stream value
  if (actualVersion >= 2) {
    stream >> jo.isFolder;
    if (actualVersion >= 3) {
      stream >> jo.uniqueId;
    }
  }
  if (stream.status() == QDataStream::Ok && actualVersion < 3 &&
      jo.uniqueId.isNull()) {
    jo.uniqueId = QUuid::createUuid();
  }

  return stream;
}

QDataStream &operator>>(QDataStream &in, JobOptions::Operation &e) {
  qint32 v = 0;
  in >> v;
  if (in.status() != QDataStream::Ok || v < JobOptions::UnknownOp ||
      v > JobOptions::Sync) {
    in.setStatus(QDataStream::ReadCorruptData);
    return in;
  }
  e = static_cast<JobOptions::Operation>(v);
  return in;
}

QDataStream &operator>>(QDataStream &in, JobOptions::SyncTiming &e) {
  qint32 v = 0;
  in >> v;
  if (in.status() != QDataStream::Ok || v < JobOptions::During ||
      v > JobOptions::UnknownTiming) {
    in.setStatus(QDataStream::ReadCorruptData);
    return in;
  }
  e = static_cast<JobOptions::SyncTiming>(v);
  return in;
}

QDataStream &operator>>(QDataStream &in, JobOptions::CompareOption &e) {
  qint32 v = 0;
  in >> v;
  if (in.status() != QDataStream::Ok || v < JobOptions::SizeAndModTime ||
      v > JobOptions::ChecksumIgnoreSize) {
    in.setStatus(QDataStream::ReadCorruptData);
    return in;
  }
  e = static_cast<JobOptions::CompareOption>(v);
  return in;
}

QDataStream &operator>>(QDataStream &in, JobOptions::JobType &e) {
  qint32 v = 0;
  in >> v;
  if (in.status() != QDataStream::Ok || v < JobOptions::UnknownJobType ||
      v > JobOptions::Download) {
    in.setStatus(QDataStream::ReadCorruptData);
    return in;
  }
  e = static_cast<JobOptions::JobType>(v);
  return in;
}
