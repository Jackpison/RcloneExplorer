#pragma once
#include "job_options.h"
#include <qfile.h>

class ListOfJobOptions : public QObject {
  Q_OBJECT

protected:
  ~ListOfJobOptions() = default;
  ListOfJobOptions();

public:
  static ListOfJobOptions *getInstance();
  bool Persist(JobOptions *jo);
  bool Forget(JobOptions *jo);
  QList<JobOptions *> &getTasks() { return tasks; }

  // Another copy's tasks.bin in `dir`, and reading one. False when it is
  // missing or damaged (`out` then holds the tasks before the damage).
  static QString fileIn(const QString &dir);
  static bool readFile(const QString &path, QList<JobOptions *> *out);
  // Adds the tasks not already here (by id) and saves; takes ownership of all.
  // Returns how many were added.
  int importTasks(QList<JobOptions *> incoming);

signals:
  void tasksListUpdated();
  // tasks.bin could not be written (a read-only folder, a full disk)
  void saveFailed(const QString &path);

private:
  static ListOfJobOptions *SavedJobOptions;
  static const QString persistenceFileName;
  static bool RestoreFromUserData(ListOfJobOptions &dataIn);
  static QString persistencePath();

  QList<JobOptions *> tasks;
  bool PersistToUserData();
};
