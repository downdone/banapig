// CONTRACT owner=diagnostics layer=diagnostics
// invariant: 内存模型由所属线程串行修改；按来源清空不影响其他来源或磁盘；写线程只接收脱敏行
// forbidden: 在写线程访问内存视图；清空时删除磁盘文件；把原始秘密交给后台写入
// lifecycle: QObject 拥有写线程；析构等待已排队写入结束；清空只刷新内存订阅者
// tests: log_pause_clear_ui, log_commands_ui, engine
// spec: docs/adr/0089-regular-logs-and-explicit-debug-capture.md
#include "Diagnostics.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <algorithm>
#include <utility>

namespace banapig {
Diagnostics::Diagnostics(QString root, QObject* parent) : QObject(parent), logPath_(root + "/logs/app.log"), writer_(new QObject) {
    writer_->moveToThread(&thread_);
    connect(&thread_, &QThread::finished, writer_, &QObject::deleteLater);
    thread_.start();
}
Diagnostics::~Diagnostics() { thread_.quit(); thread_.wait(); }
QString Diagnostics::redact(QString text) {
    // Match over extra slack so a token crossing the 4096 output cap is replaced whole, then clamp output.
    text = text.left(4096 + 8192);
    static const QRegularExpression urlCredentials(R"((https?://)[^\s/@]+:[^\s/@]+@)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression query(R"((https?://[^\s?"'<>]+)\?[^\s"'<>]*)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression authorization(R"((\bauthorization\b["']?\s*[:=]\s*["']?(?:Bearer|Basic)\s+)[^\s"'}]+)", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression fields(R"((\b(?:password|passwd|secret|token|authorization|uuid|private-key|api-key)\b["']?\s*[:=]\s*)[^\s,;}]+)", QRegularExpression::CaseInsensitiveOption);
    // Shape rules catch credentials that stand alone, outside a field-name context. Each stays narrow enough that ordinary prose survives:
    // Bearer needs a token-shaped tail, sk- needs length plus a digit/uppercase, JWT segments are 16-2048, and prefixed formats keep native alphabets.
    static const QRegularExpression bearerToken(R"((\bBearer\s+)(?=[A-Za-z0-9._~+/=-]{8,})(?=(?:[A-Za-z0-9._~+/=-]{24,}|[A-Za-z0-9._~+/=-]*[0-9._~+/=-]))[A-Za-z0-9._~+/=-]+(?![A-Za-z0-9._~+/=-]))", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression jwt(R"(\beyJ[A-Za-z0-9_-]{13,2045}\.[A-Za-z0-9_-]{16,2048}\.[A-Za-z0-9_-]{16,2048}(?![A-Za-z0-9_-]))");
    static const QRegularExpression githubToken(R"(\b(?:ghp_[A-Za-z0-9]{20,}|github_pat_[A-Za-z0-9_]{20,})(?![A-Za-z0-9_]))");
    static const QRegularExpression openAiKey(R"(\bsk-(?=[A-Za-z0-9_-]{20,512}(?![A-Za-z0-9_-]))(?=[A-Za-z0-9_-]{0,512}[0-9A-Z])[A-Za-z0-9_-]{20,512}(?![A-Za-z0-9_-]))");
    static const QRegularExpression awsAccessKey(R"(\bAKIA[0-9A-Z]{16}(?![0-9A-Z]))");
    text.replace(urlCredentials, "\\1[redacted]@"); text.replace(query, "\\1?[redacted]"); text.replace(authorization, "\\1[redacted]"); text.replace(fields, "\\1[redacted]");
    text.replace(bearerToken, "\\1[redacted]"); text.replace(jwt, "[redacted]"); text.replace(githubToken, "[redacted]"); text.replace(openAiKey, "[redacted]"); text.replace(awsAccessKey, "[redacted]");
    return text.left(4096);
}
void Diagnostics::setSecrets(const QStringList& secrets) {
    secrets_.append(secrets); secrets_.removeDuplicates();
    std::sort(secrets_.begin(), secrets_.end(), [](const QString& a, const QString& b) { return a.size() > b.size(); });
    // Report this call's overflow, not a running total: re-registering the same set must not inflate it.
    const auto overflow = std::max<qsizetype>(secrets_.size() - kMaxSecrets, 0);
    secretsTruncated_ = static_cast<int>(overflow);
    if (overflow > 0) secrets_ = secrets_.mid(0, kMaxSecrets);
}
QString Diagnostics::sanitize(QString text) const {
    return sanitize(std::move(text), secrets_);
}
QString Diagnostics::sanitize(QString text, const QStringList& secrets) {
    for (const auto& secret : secrets) if (secret.size() >= 4) text.replace(secret, "[redacted]");
    return redact(text).replace('\r', ' ').replace('\n', ' ');
}
QString Diagnostics::levelOf(const QString& line) {
    if (line.contains("[error]")) return "error";
    if (line.contains("[app]")) return "app";
    static const QRegularExpression level(R"((?:\blevel=|\[core-log\]\s+)(debug|info|warning|error|fatal)\b)", QRegularExpression::CaseInsensitiveOption);
    const auto match = level.match(line); const auto value = match.captured(1).toLower();
    return value == "fatal" ? "error" : value;
}
void Diagnostics::clearView(const QStringList& sources) {
    for(int i=lines_.size()-1;i>=0;--i){
        const auto source=QStringView(lines_[i]).sliced(qMin(qsizetype{20},lines_[i].size()));
        bool remove=sources.isEmpty();for(const auto& name:sources)if(source.startsWith("["+name+"] "))remove=true;
        if(remove){if(debugFlags_[i])--debugCount_;debugFlags_.removeAt(i);lines_.removeAt(i);}
    }
    emit viewCleared();
}
void Diagnostics::append(const QString& source, const QString& message) {
    const auto filtered = sanitize(message);
    const QString line = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss") + " [" + source + "] " + filtered;
    const bool debug=levelOf(line)=="debug";
    // Debug bursts share the bound but cannot evict all ordinary evidence.
    if((debug&&debugCount_>=1000)||lines_.size()>=2000){
        const int firstDebug=debugFlags_.indexOf(true),index=firstDebug<0?0:firstDebug;
        if(debugFlags_[index])--debugCount_;debugFlags_.removeAt(index);lines_.removeAt(index);
    }
    lines_.append(line);debugFlags_.append(debug);if(debug)++debugCount_;
    emit lineAdded(line);
    const auto path = debug?QFileInfo(logPath_).dir().filePath("debug.log"):logPath_;
    const auto pending = pending_;
    if (pending->fetch_add(1) >= (debug?384:512)) { pending->fetch_sub(1);droppedDiskLines_->fetch_add(1);return; }
    QMetaObject::invokeMethod(writer_, [path, line, pending, debug] {
        QDir().mkpath(QFileInfo(path).absolutePath());
        const int copies=debug?1:4;
        if (QFileInfo(path).size() >= (debug?1:5) * 1024 * 1024) {
            QFile::remove(path + "."+QString::number(copies));
            for (int i = copies-1; i >= 1; --i) QFile::rename(path + "." + QString::number(i), path + "." + QString::number(i + 1));
            QFile::rename(path, path + ".1");
        }
        QFile file(path);
        if (file.open(QIODevice::WriteOnly | QIODevice::Append)) { file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner); file.write(line.toUtf8() + '\n'); }
        pending->fetch_sub(1);
    }, Qt::QueuedConnection);
}
}
