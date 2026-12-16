#pragma once

#include "pch.h"
#include "remote_setup.h"

class RcloneRc;

// "Add a remote": pick a service, give it a name, sign in in the browser (or
// fill in a short form), done. rclone does every step itself, through a
// private `rclone rcd`, and writes the remote to rclone.conf as usual.
// The same window signs in again to an existing remote.
//
// A remote that is half made (sign-in cancelled, setup failed) is removed
// again, and a new remote is checked by listing it before it counts as done.
class AddRemoteDialog : public QDialog {
  Q_OBJECT

public:
  // Result codes besides Accepted / Rejected
  enum { UseRcloneConfig = 2 };

  explicit AddRemoteDialog(const QStringList &existing, QWidget *parent = nullptr);
  // Sign in again to `name` (of `type`)
  AddRemoteDialog(const QString &name, const QString &type, QWidget *parent = nullptr);
  ~AddRemoteDialog() override;

  QString remoteName() const { return mName; }
  QString remoteType() const { return mType; }
  bool openRequested() const { return mOpen; }

  void reject() override;

private:
  enum Page { ChoosePage, FormPage, QuestionPage, WorkingPage, ProblemPage, DonePage };

  RcloneRc *mRc = nullptr;
  QList<RemoteSetup::Provider> mProviders;
  QStringList mExisting;
  bool mSignInAgain = false;
  QString mName;
  QString mType;
  bool mCreated = false; // the remote may exist in rclone.conf now
  bool mFinished = false;
  bool mOpen = false;
  QPointer<QNetworkReply> mPending;
  QString mLink;

  QStackedWidget *mPages = nullptr;

  // choose
  QLineEdit *mSearch = nullptr;
  QWidget *mTiles = nullptr;
  QListWidget *mAll = nullptr;
  QLabel *mLoading = nullptr;
  QPushButton *mShowAll = nullptr;
  QVBoxLayout *mChooseLayout = nullptr;
  int mChooseStretch = -1;

  // form
  QLabel *mFormIcon = nullptr;
  QLabel *mFormTitle = nullptr;
  QLabel *mFormNote = nullptr;
  QLineEdit *mNameEdit = nullptr;
  QLabel *mNameError = nullptr;
  QLabel *mFormError = nullptr;
  QWidget *mFormBody = nullptr;
  QWidget *mMoreBody = nullptr;
  QToolButton *mMoreToggle = nullptr;
  QPushButton *mSubmit = nullptr;
  struct Field {
    RemoteSetup::Option option;
    QWidget *row = nullptr;   // label + editor, hidden for other S3 providers
    QLabel *label = nullptr;
    QWidget *editor = nullptr;
    QLineEdit *other = nullptr; // a value of one's own, for "Other…"
  };
  QList<Field> mFields;
  QString mS3Provider;

  // question
  QLabel *mQuestionText = nullptr;
  QWidget *mQuestionHost = nullptr;
  QString mQuestionState;
  RemoteSetup::Option mQuestion;
  QWidget *mAnswerEditor = nullptr;
  QLineEdit *mAnswerOther = nullptr;
  QButtonGroup *mAnswerGroup = nullptr;

  // working
  QLabel *mWorkIcon = nullptr;
  QLabel *mWorkTitle = nullptr;
  QLabel *mWorkText = nullptr;
  QWidget *mLinkRow = nullptr;

  // problem
  QLabel *mProblemTitle = nullptr;
  QLabel *mProblemText = nullptr;
  QLabel *mProblemHint = nullptr;
  QPushButton *mProblemBack = nullptr;
  QPushButton *mProblemKeep = nullptr;
  QPushButton *mProblemClose = nullptr;

  // done
  QLabel *mDoneIcon = nullptr;
  QLabel *mDoneTitle = nullptr;
  QLabel *mDoneText = nullptr;
  QPushButton *mDoneOpen = nullptr;

  void build();
  QWidget *buildChoose();
  QWidget *buildForm();
  QWidget *buildQuestion();
  QWidget *buildWorking();
  QWidget *buildProblem();
  QWidget *buildDone();
  QPushButton *rcloneConfigButton(bool large);

  void startRclone();
  void filterServices(const QString &text);
  void showList(bool list);
  const RemoteSetup::Provider *provider(const QString &type) const;
  void choose(const QString &type);
  void fillForm(const RemoteSetup::Provider &p);
  QWidget *makeEditor(const RemoteSetup::Option &o, QLineEdit **other);
  void fillChoices(QComboBox *c, QLineEdit *other, const RemoteSetup::Option &o,
                   const QString &provider);
  QString editorValue(const Field &f) const;
  void applyS3Provider();
  void submit();

  void send(const QJsonObject &body, bool create);
  void handle(const QJsonObject &answer, const QString &error);
  void ask(const RemoteSetup::Step &step);
  void answer();
  void showWorking(const QString &title, const QString &text, bool signIn);
  void checkConnection();
  void finish();
  void fail(const QString &error);
  // `connection`: the remote was made but does not connect (offer to go
  // back to the settings, or keep it). Otherwise only Close is offered.
  void problem(const QString &title, const QString &text, bool connection);
  void removeHalfMade(std::function<void()> then);
};
