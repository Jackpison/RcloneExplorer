#pragma once

#include "pch.h"

// The tinted box that says in a few short lines, each with an icon, what the
// chosen settings of a window will do.
class ExplainBox : public QFrame {
  Q_OBJECT

public:
  struct Line {
    QString icon;
    QString text; // plain text: may hold the name of a remote
  };
  explicit ExplainBox(QWidget *parent = nullptr);
  void setLines(const QList<Line> &lines);
  // room for this many short lines, also while there are fewer
  void reserveLines(int count);

protected:
  void showEvent(QShowEvent *e) override;

private:
  void fitDialog();
  struct Row {
    QLabel *icon = nullptr;
    QLabel *text = nullptr;
  };
  QGridLayout *mGrid = nullptr;
  QList<Row> mRows; // kept and reused, so a new choice does not flicker
  QList<Line> mLines;
  void paintIcons();
};
