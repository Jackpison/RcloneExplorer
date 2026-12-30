#include "rclone_commands.h"

#include <QRegularExpression>
#include "command_args.h"

namespace RcloneCommands {

QStringList statsArgs() {
  return {"--stats", "1s", "--stats-file-name-length", "0"};
}

QStringList check(const QString &source, const QString &dest,
                  const CheckOptions &o) {
  QStringList l{"check"};
  if (o.oneWay) {
    l << "--one-way";
  }
  if (o.sizeOnly) {
    l << "--size-only";
  }
  l << statsArgs() << source << dest;
  return l;
}

QStringList dedupeModes() {
  return {"newest", "oldest", "largest", "smallest", "first", "rename", "skip"};
}

QStringList dedupe(const QString &path, const QString &mode) {
  QStringList l{"dedupe", "--dedupe-mode",
                dedupeModes().contains(mode) ? mode : QString("skip")};
  l << statsArgs() << path;
  return l;
}

QStringList cleanup(const QString &remote) {
  return {"cleanup", remote};
}

QStringList copy(const QString &source, const QString &dest, bool move) {
  QStringList l{move ? "move" : "copy"};
  l << statsArgs() << source << dest;
  return l;
}

QStringList bisync(const QString &path1, const QString &path2,
                   const BisyncOptions &o) {
  QStringList l{"bisync"};
  if (o.resync) {
    l << "--resync";
  }
  if (o.dryRun) {
    l << "--dry-run";
  }
  l << statsArgs() << path1 << path2;
  return l;
}

QStringList cacheModes() { return {"off", "minimal", "writes", "full"}; }

QStringList mountArgs(const MountOptions &o, const QString &globalOptions) {
  const QStringList global = splitArguments(globalOptions);
  auto globalSets = [&](const QString &name) {
    for (const QString &a : global) {
      if (a == name || a.startsWith(name + "=")) {
        return true;
      }
    }
    return false;
  };

  QStringList l;
  if (!globalSets("--vfs-cache-mode") && cacheModes().contains(o.cacheMode) &&
      o.cacheMode != "off") {
    l << "--vfs-cache-mode" << o.cacheMode;
  }
  if (o.readOnly && !globalSets("--read-only")) {
    l << "--read-only";
  }
  if (!o.volumeName.trimmed().isEmpty() && !globalSets("--volname") &&
      !globalSets("--volume-name")) {
    l << "--volname" << o.volumeName.trimmed();
  }
  l << splitArguments(o.extra);
  l << global;
  return l;
}

QString globEscape(const QString &text) {
  QString out;
  out.reserve(text.size() * 2);
  for (const QChar c : text) {
    if (QStringLiteral("*?[]{}\\").contains(c)) {
      out += QLatin1Char('\\');
    }
    out += c;
  }
  return out;
}

QString fileSpec(const QString &type, const QString &remote, const QString &path) {
  const bool atTop = !path.isEmpty() && path != QLatin1String(".") && !path.contains('/');
  return remote + ":" + (atTop && type == QLatin1String("filelu") ? "./" : "") + path;
}

QStringList cat(const QString &fileSpec, const QStringList &options) {
  QStringList l = QStringList{"cat"} + options;
  // the remote's name has no slash: a local path is never taken for one
  static const QRegularExpression top(R"(^([^:/\\]+:)\./([^/]+)$)",
                                      QRegularExpression::DotMatchesEverythingOption);
  const auto m = top.match(fileSpec);
  if (m.hasMatch()) {
    return l << "--include" << "/" + globEscape(m.captured(2)) << "--max-depth" << "1"
             << "--" << m.captured(1);
  }
  return l << "--" << fileSpec;
}

bool validBandwidth(const QString &limit) {
  const QString l = limit.trimmed();
  if (l.isEmpty()) {
    return true;
  }
  static const QString rate = QStringLiteral(R"((?:off|\d+(?:\.\d+)?(?:[BKMGTP](?:iB?)?)?))");
  static const QRegularExpression single(
      QStringLiteral("^%1(?::%1)?$").arg(rate), QRegularExpression::CaseInsensitiveOption);
  static const QRegularExpression slot(
      QStringLiteral(R"(^(?:(?:Mon|Tue|Wed|Thu|Fri|Sat|Sun)-)?(?:[01]?\d|2[0-3]):[0-5]\d,%1(?::%1)?$)").arg(rate),
      QRegularExpression::CaseInsensitiveOption);
  const QStringList parts = l.split(QLatin1Char(' '), Qt::SkipEmptyParts);
  if (parts.size() == 1 && single.match(parts.first()).hasMatch()) {
    return true;
  }
  for (const QString &p : parts) {
    if (!slot.match(p).hasMatch()) {
      return false;
    }
  }
  return true;
}

QStringList withBandwidth(const QStringList &args, const QString &limit) {
  const QString l = limit.trimmed();
  if (l.isEmpty() || !validBandwidth(l)) {
    return args;
  }
  for (const QString &a : args) {
    if (a == "--bwlimit" || a.startsWith("--bwlimit=")) {
      return args;
    }
  }
  return QStringList(args) << "--bwlimit" << l;
}

namespace {

// "10M", "512K", "1.5G" (an optional "i" / "iB" / "B" after the unit) in
// MiB/s; -1 when it is no plain rate.
double rateMiB(const QString &text) {
  static const QRegularExpression re(R"(^(\d+(?:\.\d+)?)([KMG])(?:i?B)?$)",
                                     QRegularExpression::CaseInsensitiveOption);
  const auto m = re.match(text);
  if (!m.hasMatch()) {
    return -1;
  }
  const double v = m.captured(1).toDouble();
  const QChar unit = m.captured(2).at(0).toUpper();
  return unit == 'K' ? v / 1024 : unit == 'G' ? v * 1024 : v;
}

QString rateText(double mib) {
  if (mib >= 1 && qAbs(mib - qRound(mib)) < 0.0001) {
    return QString("%1M").arg(qRound(mib));
  }
  return QString("%1K").arg(qMax(1, qRound(mib * 1024)));
}

bool hasOption(const QStringList &args, const QString &name) {
  for (const QString &a : args) {
    if (a == name || a.startsWith(name + "=")) {
      return true;
    }
  }
  return false;
}

} // namespace

bool parseSimpleBandwidth(const QString &limit, SimpleBandwidth *out) {
  SimpleBandwidth b;
  const QString l = limit.trimmed();
  if (l.isEmpty() || l.compare("off", Qt::CaseInsensitive) == 0) {
    *out = b;
    return true;
  }
  const QStringList parts = l.split(QLatin1Char(' '), Qt::SkipEmptyParts);
  if (parts.size() == 1) {
    const double v = rateMiB(parts[0]);
    if (v <= 0) {
      return false;
    }
    b.on = true;
    b.mbps = v;
    *out = b;
    return true;
  }
  static const QRegularExpression slot(R"(^((?:[01]\d|2[0-3]):[0-5]\d),(\S+)$)");
  if (parts.size() != 2) {
    return false;
  }
  const auto first = slot.match(parts[0]);
  const auto second = slot.match(parts[1]);
  if (!first.hasMatch() || !second.hasMatch() ||
      second.captured(2).compare("off", Qt::CaseInsensitive) != 0 ||
      first.captured(1) == second.captured(1)) {
    return false;
  }
  const double v = rateMiB(first.captured(2));
  if (v <= 0) {
    return false;
  }
  b.on = true;
  b.mbps = v;
  b.hours = true;
  b.from = first.captured(1);
  b.to = second.captured(1);
  *out = b;
  return true;
}

QString composeBandwidth(const SimpleBandwidth &b) {
  if (!b.on || b.mbps <= 0) {
    return QString();
  }
  const QString rate = rateText(b.mbps);
  if (!b.hours || b.from == b.to) {
    return rate;
  }
  return QString("%1,%2 %3,off").arg(b.from, rate, b.to);
}

QStringList withTransferDefaults(const QStringList &args, const TransferDefaults &d) {
  static const QStringList copying = {"copy", "move", "sync", "copyto", "moveto"};
  if (args.isEmpty() || !copying.contains(args.first())) {
    return args; // check, two-way sync, dedupe, cleanup... keep their own rules
  }
  QStringList l(args);
  if (d.transfers > 0 && d.transfers != 4 && !hasOption(args, "--transfers")) {
    l << "--transfers" << QString::number(d.transfers);
  }
  if (d.retries > 0 && d.retries != 3 && !hasOption(args, "--retries")) {
    l << "--retries" << QString::number(d.retries);
  }
  if (d.checksum && !hasOption(args, "--checksum") && !hasOption(args, "-c") &&
      !hasOption(args, "--size-only")) {
    l << "--checksum";
  }
  const bool ownChoice = hasOption(args, "--ignore-existing") ||
                         hasOption(args, "--update") || hasOption(args, "-u");
  if (!ownChoice) {
    if (d.existing == "skip") {
      l << "--ignore-existing";
    } else if (d.existing == "newer") {
      l << "--update";
    }
  }
  return l;
}

MountDefaults parseMountDefaults(const QString &options) {
  MountDefaults m;
  const QStringList args = splitArguments(options);
  QStringList rest;
  // the value of an option written as "--name value" or "--name=value"
  auto take = [&](int &i, const QString &name, QString *value) {
    const QString &a = args[i];
    if (a.startsWith(name + "=")) {
      *value = a.mid(name.size() + 1);
      return true;
    }
    if (a == name && i + 1 < args.size()) {
      *value = args[++i];
      return true;
    }
    return false;
  };
  static const QRegularExpression wholeGb(R"(^(\d{1,5})G(?:i?B)?$)",
                                          QRegularExpression::CaseInsensitiveOption);
  for (int i = 0; i < args.size(); ++i) {
    QString v;
    const int start = i;
    if (take(i, "--vfs-cache-mode", &v)) {
      if (cacheModes().contains(v)) {
        m.cacheMode = v;
        continue;
      }
    } else if (take(i, "--vfs-cache-max-size", &v)) {
      const auto g = wholeGb.match(v);
      if (g.hasMatch() && g.captured(1).toInt() > 0) {
        m.maxCacheGb = g.captured(1).toInt();
        continue;
      }
    } else if (take(i, "--cache-dir", &v)) {
      if (!v.trimmed().isEmpty()) {
        m.cacheDir = v;
        continue;
      }
    }
    // not one the Drives page shows: kept as typed
    for (int k = start; k <= i; ++k) {
      rest << args[k];
    }
  }
  m.extra = joinArguments(rest);
  return m;
}

QString composeMountDefaults(const MountDefaults &m) {
  QStringList l;
  if (m.maxCacheGb > 0) {
    l << "--vfs-cache-max-size" << QString("%1G").arg(m.maxCacheGb);
  }
  if (!m.cacheDir.trimmed().isEmpty()) {
    l << "--cache-dir" << m.cacheDir.trimmed();
  }
  l << splitArguments(m.extra);
  return joinArguments(l);
}

} // namespace RcloneCommands
