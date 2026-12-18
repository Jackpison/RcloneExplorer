#pragma once

#include "pch.h"
#include "theme.h"

// Sidebar entries of the main window and the Settings window: rounded
// highlight, gold text and filled icon when selected, optional count badge.

enum NavRole {
  KindRole = Qt::UserRole + 1, // "page" or "remote"
  TargetRole,                  // page index or remote name
  TypeRole,                    // remote type
  BadgeRole,                   // number shown on the right (0 = none)
  FilledIconRole,              // icon used while selected (Windows 11 style)
  DotRole                      // true: a small gold dot on the right (update ready)
};

// Sidebar entry: rounded highlight, gold text and icon when selected,
// optional count badge on the right.
class NavDelegate : public QStyledItemDelegate {
public:
  using QStyledItemDelegate::QStyledItemDelegate;

  QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
    return QSize(200, 42);
  }

  void paint(QPainter *p, const QStyleOptionViewItem &opt,
             const QModelIndex &index) const override {
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    const bool selected = opt.state & QStyle::State_Selected;
    const bool hover = opt.state & QStyle::State_MouseOver;
    const QRectF r = QRectF(opt.rect).adjusted(6, 3, -6, -3);
    if (selected || hover) {
      p->setPen(Qt::NoPen);
      p->setBrush(selected ? Theme::color("navSel") : Theme::color("subtleHover"));
      p->drawRoundedRect(r, 10, 10);
    }
    QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
    if (selected && index.data(FilledIconRole).isValid()) {
      icon = index.data(FilledIconRole).value<QIcon>();
    }
    const QRect iconRect(int(r.left()) + 14, int(r.center().y()) - 11, 22, 22);
    icon.paint(p, iconRect, Qt::AlignCenter, selected ? QIcon::Selected : QIcon::Normal);

    QFont f = Theme::uiFont(1.04);
    if (selected) {
      f.setWeight(QFont::DemiBold);
    }
    p->setFont(f);
    p->setPen(selected ? Theme::color("accentText") : Theme::color("text"));

    const int badge = index.data(BadgeRole).toInt();
    QRectF textRect(iconRect.right() + 14, r.top(), r.right() - iconRect.right() - 24, r.height());
    if (badge > 0) {
      const QString b = QString::number(badge);
      QFont bf = Theme::uiFont(0.85);
      bf.setWeight(QFont::DemiBold);
      const qreal w = qMax<qreal>(22, QFontMetricsF(bf).horizontalAdvance(b) + 12);
      const QRectF pill(r.right() - 12 - w, r.center().y() - 11, w, 22);
      p->setPen(Qt::NoPen);
      p->setBrush(selected ? Theme::color("accentBtn") : Theme::color("tile"));
      p->drawRoundedRect(pill, 11, 11);
      p->setFont(bf);
      p->setPen(selected ? Theme::color("onAccent") : Theme::color("text2"));
      p->drawText(pill, Qt::AlignCenter, b);
      p->setFont(f);
      p->setPen(selected ? Theme::color("accentText") : Theme::color("text"));
      textRect.setRight(pill.left() - 8);
    }
    if (index.data(DotRole).toBool()) {
      const QPointF c(r.right() - 18, r.center().y());
      p->setPen(Qt::NoPen);
      p->setBrush(Theme::color("accentText"));
      p->drawEllipse(c, 4.5, 4.5);
      textRect.setRight(c.x() - 12);
      p->setPen(selected ? Theme::color("accentText") : Theme::color("text"));
    }
    const QString text = QFontMetrics(f).elidedText(
        index.data(Qt::DisplayRole).toString(), Qt::ElideRight, int(textRect.width()));
    p->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);
    p->restore();
  }
};

