#pragma once

#include "mirror.h"
#include "pch.h"

class MirrorArrow;
class MirrorPlaceBox;

// New / edit mirror: the folder it copies from and the folder it copies to
// next to each other (sizes and file counts are looked up), one way or both
// ways, what happens to removed files, and files to skip. One way can have
// several destinations.
class MirrorDialog : public QDialog {
  Q_OBJECT

public:
  // `remotes`: name -> type. `existing` is null for a new mirror.
  MirrorDialog(const QMap<QString, QString> &remotes, const QStringList &order,
               const QList<Mirror::Plan> &all,
               const Mirror::Plan *existing, QWidget *parent = nullptr);
  ~MirrorDialog();

  Mirror::Plan plan() const { return mPlan; }
  // a new mirror of this folder ("" = the whole remote), as picked elsewhere
  void presetSource(const QString &remote, const QString &path);
  // a new mirror of a folder on this PC ("" = still to be picked)
  void presetLocal(const QString &path);

private:
  QMap<QString, QString> mRemotes;
  QStringList mOrder; // remotes in sidebar order
  QList<Mirror::Plan> mAll;
  Mirror::Plan mPlan;
  bool mEditing = false;

  // One side: the source, or a destination.
  struct Place {
    bool chosen = false;
    QString remote; // empty = this PC
    QString path;   // empty = the whole remote
    enum State { Unknown, Loading, Missing, Empty, Holds, Failed } state = Unknown;
    qint64 files = 0, bytes = 0;
    int serial = 0; // tells the answers of older size checks apart

    QWidget *widget = nullptr;
    MirrorPlaceBox *box = nullptr;
    QPushButton *change = nullptr;
    QToolButton *remove = nullptr;
    QLabel *info = nullptr;
  };
  Place mSource;
  QList<std::shared_ptr<Place>> mDests; // at least one; both ways uses the first
  int mSerial = 0;
  QList<QProcess *> mRunning;

  MirrorArrow *mArrow = nullptr;
  QVBoxLayout *mDestLayout = nullptr;
  QPushButton *mAddDest = nullptr;
  QPushButton *mOneWay = nullptr, *mBothWays = nullptr;
  struct WayRow {
    QLabel *icon = nullptr;
    QLabel *text = nullptr;
  };
  std::array<WayRow, 4> mWay; // what the chosen direction does
  QComboBox *mMode = nullptr;
  QCheckBox *mDocs = nullptr;
  QLabel *mDocsNote = nullptr;
  QToolButton *mSkipToggle = nullptr;
  QWidget *mSkipBox = nullptr;
  QPlainTextEdit *mExclude = nullptr;
  QLabel *mError = nullptr;

  bool bothWays() const;
  Mirror::DeleteMode mode() const;
  struct WayLine {
    QString icon;
    QString text;
  };
  QList<WayLine> wayLines() const;
  void showWay();
  void setBothWays(bool on);
  void fillModes();
  QWidget *buildSkipBox();
  void buildPlace(Place &p, QWidget *parent);
  void addDest(const Mirror::Target *t = nullptr);
  void choose(Place *p);
  void pick(Place *p, const QString &remote);
  void setPlace(Place *p, const QString &remote, const QString &path);
  void showPlace(const Place &p);
  void lookInside(Place *p);
  void showInfo(const Place &p);
  void updateAll();
  bool isDrive(const Place &p) const;
  void save();
};
