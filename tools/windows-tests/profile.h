// Finds out what keeps the window busy on Windows. Not part of the app: the
// "profile" job of windows-tests.yml puts this into a test build of its own.
// It drives the window from inside, stops the window's thread every
// millisecond to see which functions it is in, and writes the functions that
// were seen most to RE_PROFILE_OUT.
#pragma once
#include <QtWidgets>
#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

namespace Profile {
constexpr int kDepth = 100, kMost = 20000;
struct Stack {
  int n;
  DWORD64 pc[kDepth];
};

class Sampler : public QThread {
public:
  Sampler() : mStacks(new Stack[kMost]) {
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &mTarget, 0, FALSE,
                    DUPLICATE_SAME_ACCESS);
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
  }
  QAtomicInt on = 0;
  int count = 0;

  void run() override {
    timeBeginPeriod(1);
    while (true) {
      Sleep(1);
      if (!on.loadAcquire() || count >= kMost) {
        continue;
      }
      // nothing is allocated while the other thread stands still
      Stack &s = mStacks[count];
      s.n = 0;
      if (SuspendThread(mTarget) == DWORD(-1)) {
        continue;
      }
      CONTEXT c = {};
      c.ContextFlags = CONTEXT_FULL;
      if (GetThreadContext(mTarget, &c)) {
        while (c.Rip && s.n < kDepth) {
          s.pc[s.n++] = c.Rip;
          DWORD64 base = 0;
          PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr);
          if (!f) {
            DWORD64 ret = 0;
            SIZE_T got = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(c.Rsp), &ret, 8, &got)) {
              break;
            }
            c.Rip = ret;
            c.Rsp += 8;
          } else {
            void *data = nullptr;
            DWORD64 frame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, nullptr);
          }
        }
      }
      ResumeThread(mTarget);
      ++count;
    }
  }

  static QString name(DWORD64 pc) {
    static QHash<DWORD64, QString> known;
    if (const auto it = known.constFind(pc); it != known.cend()) {
      return it.value();
    }
    alignas(SYMBOL_INFOW) char room[sizeof(SYMBOL_INFOW) + 1200] = {};
    auto *s = reinterpret_cast<SYMBOL_INFOW *>(room);
    s->SizeOfStruct = sizeof(SYMBOL_INFOW);
    s->MaxNameLen = 599;
    DWORD64 off = 0;
    IMAGEHLP_MODULEW64 m = {};
    m.SizeOfStruct = sizeof(m);
    SymGetModuleInfoW64(GetCurrentProcess(), pc, &m);
    QString n = QString::fromWCharArray(m.ModuleName) + "!";
    n += SymFromAddrW(GetCurrentProcess(), pc, &off, s) ? QString::fromWCharArray(s->Name) : "?";
    return known[pc] = n.left(150);
  }

  void report(QTextStream &out, const QString &what, int steps) {
    out << "\n=== " << what << ": " << count << " samples, " << steps << " steps\n";
    QHash<QString, int> in, top;
    for (int i = 0; i < count; ++i) {
      QSet<QString> seen;
      for (int k = 0; k < mStacks[i].n; ++k) {
        seen.insert(name(mStacks[i].pc[k]));
      }
      for (const QString &n : seen) {
        ++in[n];
      }
      if (mStacks[i].n) {
        ++top[name(mStacks[i].pc[0])];
      }
    }
    const auto list = [&](const QHash<QString, int> &h, int most) {
      QList<QPair<int, QString>> l;
      for (auto it = h.cbegin(); it != h.cend(); ++it) {
        l.append({it.value(), it.key()});
      }
      std::sort(l.begin(), l.end(), std::greater<>());
      for (const auto &e : l.mid(0, most)) {
        out << QString("%1 %2%  %3\n").arg(e.first, 6).arg(100.0 * e.first / qMax(1, count), 5, 'f', 1).arg(e.second);
      }
    };
    out << "-- busy in, or in something it called\n";
    list(in, 110);
    out << "-- busy in\n";
    list(top, 25);
    out.flush();
  }

private:
  HANDLE mTarget = nullptr;
  Stack *mStacks;
};

inline void wait(int ms) {
  QEventLoop l;
  QTimer::singleShot(ms, &l, &QEventLoop::quit);
  l.exec();
}

inline void click(QWidget *t, QPoint p) {
  const QPointF g = t->mapToGlobal(QPointF(p));
  QMouseEvent a(QEvent::MouseButtonPress, p, g, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
  QMouseEvent b(QEvent::MouseButtonRelease, p, g, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
  QApplication::sendEvent(t, &a);
  QApplication::sendEvent(t, &b);
}

inline void run(QWidget *w) {
  QFile f(qEnvironmentVariable("RE_PROFILE_OUT"));
  if (!f.open(QIODevice::WriteOnly)) {
    return;
  }
  QTextStream out(&f);
  auto *s = new Sampler;
  s->start(QThread::HighestPriority);
  // counts only the time the window is busy
  auto *d = QAbstractEventDispatcher::instance();
  bool measuring = false;
  QObject::connect(d, &QAbstractEventDispatcher::awake, w, [&]() { s->on.storeRelease(measuring); });
  QObject::connect(d, &QAbstractEventDispatcher::aboutToBlock, w, [&]() { s->on.storeRelease(0); });
  const auto measure = [&](const QString &what, int steps, const std::function<void()> &go) {
    wait(700);
    s->count = 0;
    measuring = true;
    s->on.storeRelease(1);
    go();
    wait(500);
    measuring = false;
    s->on.storeRelease(0);
    wait(20);
    s->report(out, what, steps);
  };
  const auto resizes = [&]() {
    for (int i = 0; i < 40; ++i) {
      w->resize(w->width() + (i < 20 ? -12 : 12), w->height());
      wait(10);
    }
  };
  const auto paints = [&](const QString &what) {
    out << "\n=== painting, " << what << "\n";
    for (QWidget *x : w->findChildren<QWidget *>()) {
      if (!x->isVisible() || x->isWindow()) {
        continue;
      }
      QElapsedTimer t;
      t.start();
      for (int i = 0; i < 5; ++i) {
        x->repaint();
      }
      const double ms = t.nsecsElapsed() / 5e6;
      if (ms > 1.5) {
        out << QString("%1 ms  %2 %3 %4x%5%6\n").arg(ms, 6, 'f', 2).arg(x->metaObject()->className(), x->objectName())
                   .arg(x->width()).arg(x->height()).arg(x->internalWinId() ? " NATIVE" : "");
      }
    }
  };
  w->resize(1320, 760);
  wait(6000);
  const auto lists = w->findChild<QWidget *>("NavPane")->findChildren<QListWidget *>();
  const auto nav = [&](int l, int row) {
    click(lists[l]->viewport(), lists[l]->visualItemRect(lists[l]->item(row)).center());
  };
  measure("resize Home", 40, resizes);
  measure("open a remote", 1, [&]() { nav(1, 0); wait(1500); });
  paints("files");
  measure("resize files", 40, resizes);
  for (auto *t : w->findChildren<QTreeView *>()) {
    if (t->isVisible()) {
      click(t->viewport(), t->visualRect(t->indexAt(QPoint(60, 80))).center());
    }
  }
  wait(1000);
  measure("resize files, one selected", 40, resizes);
  // the same again while another program reads the window, as screen readers,
  // password managers and the touch keyboard do
  QFile(f.fileName() + ".ready").open(QIODevice::WriteOnly);
  for (int i = 0; i < 300 && !QFile::exists(f.fileName() + ".go"); ++i) {
    wait(100);
  }
  measure("resize files, window being read", 40, resizes);
  measure("resize Home, window being read", 40, [&]() { nav(0, 0); wait(300); resizes(); });
  measure("open a remote, window being read", 1, [&]() { nav(1, 0); wait(1500); });
  auto *theme = w->findChild<QAbstractButton *>("ThemeSwitch");
  measure("light and dark", 4, [&]() {
    for (int i = 0; i < 4; ++i) {
      theme->click();
      wait(900);
    }
  });
  out.flush();
  f.close();
  _exit(0);
}

inline void start(QWidget *w) {
  QTimer::singleShot(0, w, [w]() { run(w); });
}
} // namespace Profile
