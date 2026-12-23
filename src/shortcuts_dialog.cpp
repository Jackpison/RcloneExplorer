#include "shortcuts_dialog.h"
#include "theme.h"

namespace {
QString keys(const QList<QKeySequence> &list) {
  QStringList out;
  for (const QKeySequence &k : list) {
    out << k.toString(QKeySequence::NativeText);
  }
  return out.join(QObject::tr("  or  "));
}
} // namespace

void ShowShortcutsDialog(QWidget *parent) {
  QDialog dialog(parent);
  dialog.setWindowTitle(QObject::tr("Keyboard shortcuts"));
  dialog.resize(560, 700);
  auto *v = new QVBoxLayout(&dialog);

  auto *tree = new QTreeWidget;
  tree->setColumnCount(2);
  tree->setHeaderHidden(true);
  tree->setRootIsDecorated(false);
  tree->setSelectionMode(QAbstractItemView::NoSelection);
  tree->setFocusPolicy(Qt::NoFocus);
  tree->header()->setStretchLastSection(false);
  tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

  using K = QKeySequence;
  const struct {
    QString group;
    QList<std::pair<QString, QList<K>>> rows;
  } groups[] = {
      {QObject::tr("Files"),
       {{QObject::tr("Open"), {K(Qt::Key_Enter)}},
        {QObject::tr("Preview"), {K(Qt::Key_Space)}},
        {QObject::tr("Download"), {K(QObject::tr("Ctrl+D"))}},
        {QObject::tr("Upload here"), {K(QObject::tr("Ctrl+U"))}},
        {QObject::tr("Rename"), {K(Qt::Key_F2)}},
        {QObject::tr("New folder"), {K(Qt::Key_F7)}},
        {QObject::tr("Delete"), {
#ifdef Q_OS_MACOS
                                      K(Qt::CTRL | Qt::Key_Backspace)
#else
                                      K(Qt::Key_Delete)
#endif
                                  }},
        {QObject::tr("Clear the selection"), {K(Qt::Key_Escape)}}}},
      {QObject::tr("Moving around"),
       {{QObject::tr("Back"), {K(Qt::ALT | Qt::Key_Left)}},
        {QObject::tr("Forward"), {K(Qt::ALT | Qt::Key_Right)}},
        {QObject::tr("Up one folder"), {K(Qt::ALT | Qt::Key_Up), K(Qt::Key_Backspace)}},
        {QObject::tr("Refresh"), {K(K::Refresh)}},
        {QObject::tr("Type a path"), {K(QObject::tr("Ctrl+L")), K(QObject::tr("Alt+D"))}},
        {QObject::tr("Filter this folder"), {K(K::Find)}},
        {QObject::tr("Search"), {K(QObject::tr("Ctrl+Shift+F"))}}}},
      {QObject::tr("Tabs and views"),
       {{QObject::tr("New tab"), {K(K::AddTab)}},
        {QObject::tr("Close tab"), {K(K::Close)}},
        {QObject::tr("Icons view"), {K(QObject::tr("Ctrl+Shift+1"))}},
        {QObject::tr("Details view"), {K(QObject::tr("Ctrl+Shift+2"))}},
        {QObject::tr("Show or hide the details pane"), {K(QObject::tr("Alt+P"))}}}},
      {QObject::tr("App"),
       {{QObject::tr("Find a setting (in Settings)"), {K(K::Find)}},
        {QObject::tr("Quit"), {K(QObject::tr("Ctrl+Q"))}}}},
  };

  QFont bold = tree->font();
  bold.setBold(true);
  bool first = true;
  for (const auto &g : groups) {
    if (!first) {
      new QTreeWidgetItem(tree, QStringList()); // a little room between groups
    }
    first = false;
    auto *head = new QTreeWidgetItem(tree, {g.group});
    head->setFont(0, bold);
    head->setFlags(Qt::NoItemFlags);
    head->setForeground(0, Theme::color("accentText"));
    for (const auto &[what, seq] : g.rows) {
      auto *row = new QTreeWidgetItem(tree, {what, keys(seq)});
      row->setFlags(Qt::ItemIsEnabled);
    }
  }
  v->addWidget(tree, 1);

  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  v->addWidget(buttons);
  dialog.exec();
}
