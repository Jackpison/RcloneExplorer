#include "data_store.h"
#include "safe_file.h"
#include "theme.h"
#include "transfer_history_dialog.h"
#include "utils.h"

namespace TransferHistory {

namespace {
QString file() { return QDir(DataStore::folder()).filePath("transfer_history.json"); }

QJsonArray read() {
  // what an interrupted save left complete beside the file is the newest
  for (const QString &path : {PendingSaveFile(file()), file()}) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > 8 * 1024 * 1024) {
      continue;
    }
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &error);
    if (error.error == QJsonParseError::NoError && doc.isArray()) {
      return doc.array();
    }
  }
  return {};
}

void write(const QJsonArray &array) {
  WriteFileSafely(file(), QJsonDocument(array).toJson(QJsonDocument::Compact));
}
} // namespace

QList<Entry> load() { return fromJson(read()); }

void add(const Entry &entry) {
  QList<Entry> list = load();
  list.prepend(entry);
  write(toJson(list)); // toJson keeps the newest MaxEntries
}

void clear() { write(QJsonArray()); }

} // namespace TransferHistory


TransferHistoryDialog::TransferHistoryDialog(QWidget *parent) : QDialog(parent) {
  setWindowTitle(tr("Transfer history"));
  resize(820, 560);
  auto *v = new QVBoxLayout(this);
  auto *hint = new QLabel(tr("Finished uploads, downloads and tasks, newest first. "
                             "Point at an entry to see where it went."));
  hint->setProperty("secondary", true);
  hint->setWordWrap(true);
  v->addWidget(hint);

  mTree = new QTreeWidget;
  mTree->setColumnCount(3);
  mTree->setHeaderLabels({tr("Finished"), tr("Transfer"), tr("Result")});
  mTree->setRootIsDecorated(false);
  mTree->setUniformRowHeights(true);
  mTree->header()->setStretchLastSection(false);
  mTree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  mTree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
  mTree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
  v->addWidget(mTree, 1);

  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto *clear = buttons->addButton(tr("Clear history"), QDialogButtonBox::ResetRole);
  clear->setProperty("destructive", true);
  clear->setAutoDefault(false); // Enter closes; clearing needs a deliberate click
  buttons->button(QDialogButtonBox::Close)->setDefault(true);
  QObject::connect(clear, &QPushButton::clicked, this, [this]() {
    if (Theme::confirm(this, tr("Clear history"), tr("Remove the whole transfer history?"),
                       tr("Only this list is removed. Your files are not touched."),
                       tr("Clear history"), tr("Keep it"))) {
      TransferHistory::clear();
      fill();
    }
  });
  QObject::connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
  v->addWidget(buttons);
  fill();
}

void TransferHistoryDialog::fill() {
  mTree->clear();
  const auto list = TransferHistory::load();
  if (list.isEmpty()) {
    auto *it = new QTreeWidgetItem(mTree, {tr("Nothing yet. Finished transfers appear here.")});
    it->setFlags(Qt::NoItemFlags);
    mTree->setFirstColumnSpanned(0, QModelIndex(), true);
    return;
  }
  QList<QTreeWidgetItem *> items;
  items.reserve(list.size());
  for (const auto &e : list) {
    const QString when = QLocale().toString(e.finished.toLocalTime(), QLocale::ShortFormat);
    QString result = e.result == QLatin1String("done")     ? tr("Done")
                     : e.result == QLatin1String("failed") ? tr("Failed")
                                                           : tr("Stopped");
    if (!e.summary.isEmpty() && e.result != QLatin1String("failed")) {
      result = e.summary;
    }
    auto *it = new QTreeWidgetItem({when, e.title, result});
    it->setIcon(2, Theme::icon(e.result == QLatin1String("done") ? "checkmark" : "close"));
    if (e.result == QLatin1String("failed")) {
      it->setForeground(2, Theme::color("critical"));
    }
    QStringList tip;
    if (!e.source.isEmpty()) {
      tip << tr("From: %1").arg(e.source);
    }
    if (!e.dest.isEmpty()) {
      tip << tr("To: %1").arg(e.dest);
    }
    const QString plain = PlainToolTip(tip.join('\n'));
    for (int c = 0; c < 3; ++c) {
      it->setToolTip(c, plain);
    }
    items << it;
  }
  mTree->addTopLevelItems(items);
}
