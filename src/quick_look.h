#pragma once

#include <QDialog>

class QLabel;
class QPlainTextEdit;
class QProcess;
class QStackedWidget;

// A quick look at one file without downloading it to a folder: photos (up to
// Thumbnails::kMaxBytes) and the start of text files. Opened with the space
// bar or "Preview" in the menu; rclone reads the file in the background and
// is stopped when the window closes.
class QuickLook : public QDialog {
  Q_OBJECT

public:
  enum Kind { None, Image, Text };
  static Kind kind(const QString &name);
  static constexpr qint64 kTextBytes = 256 * 1024;

  // `spec` is what rclone reads ("remote:path" or a local path)
  QuickLook(const QString &spec, const QString &name, quint64 size, QWidget *parent);
  ~QuickLook() override;

signals:
  void openRequested(); // "Open" downloads it and opens it in its usual app

protected:
  void resizeEvent(QResizeEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  void showMessage(const QString &text);
  void showImage(const QImage &image);
  void fitImage();

  QStackedWidget *mStack = nullptr;
  QLabel *mMessage = nullptr;
  QLabel *mPicture = nullptr;
  QPlainTextEdit *mText = nullptr;
  QLabel *mNote = nullptr;
  QProcess *mProcess = nullptr;
  QImage mImage;
};
