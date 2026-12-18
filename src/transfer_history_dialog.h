#pragma once

#include "transfer_history.h"

#include <QDialog>

class QTreeWidget;

// The finished transfers, newest first, with "Clear history".
class TransferHistoryDialog : public QDialog {
  Q_OBJECT
public:
  explicit TransferHistoryDialog(QWidget *parent = nullptr);

private:
  void fill();
  QTreeWidget *mTree = nullptr;
};
