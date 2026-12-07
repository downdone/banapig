// CONTRACT owner=core layer=core
// invariant: version probes are bounded and never become managed runtime sessions
// forbidden: running arbitrary command arguments from version output
// lifecycle: owned probe process terminates on timeout and completes once
// tests: core_update_tests, core_readiness_tests
// spec: docs/architecture.md
#include "domain/LocalizedText.h"
#include "CoreVersionProbe.h"
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QTimer>
#include <memory>
namespace banapig {
void CoreVersionProbe::cancel() { if (process_) { process_->setProperty("cancelled",true); process_->kill(); } }
void CoreVersionProbe::inspect(const QString& path,Completion done) {
    if (process_) { done(Result::fail(localized("CoreVersionProbe","A core version check is already running"))); return; } auto* process=new QProcess(this); process_=process; process->setProgram(path); process->setArguments({"-v"}); process->setWorkingDirectory(QFileInfo(path).absolutePath()); auto env=QProcessEnvironment::systemEnvironment(); for (const auto& key:env.keys()) if (key.startsWith("CLASH_")||key=="SAFE_PATHS"||key=="SKIP_SAFE_PATH_CHECK") env.remove(key); env.insert("SKIP_SAFE_PATH_CHECK","false"); process->setProcessEnvironment(env); auto* timer=new QTimer(process); timer->setSingleShot(true); auto completion=std::make_shared<Completion>(std::move(done)); connect(timer,&QTimer::timeout,process,[process] { process->setProperty("timedOut",true); process->kill(); });
    connect(process,&QProcess::errorOccurred,this,[this,process,completion](QProcess::ProcessError error) { if (error!=QProcess::FailedToStart) return; process_=nullptr; auto done=std::move(*completion); process->deleteLater(); if (done) done(Result::fail(localized("CoreVersionProbe","The core version check could not start"))); });
    const auto collect=[process] { auto bytes=process->property("output").toByteArray(); bytes+=process->readAllStandardOutput(); bytes+=process->readAllStandardError(); if (bytes.size()>8192) { bytes.truncate(8192); process->setProperty("oversize",true); process->kill(); } process->setProperty("output",bytes); }; connect(process,&QProcess::readyReadStandardOutput,process,collect); connect(process,&QProcess::readyReadStandardError,process,collect);
    connect(process,&QProcess::finished,this,[this,process,completion,collect](int code,QProcess::ExitStatus status) { collect(); process_=nullptr; const auto output=QString::fromUtf8(process->property("output").toByteArray()); static const QRegularExpression version("^Mihomo Meta (v[0-9]+\\.[0-9]+\\.[0-9]+(?:[-+][A-Za-z0-9.-]+)?) windows amd64(?: |$)"); const auto match=version.match(output); Result result; if (process->property("cancelled").toBool()) result=Result::fail(localized("CoreVersionProbe","The core check was cancelled")); else if (process->property("timedOut").toBool()||process->property("oversize").toBool()||code!=0||status!=QProcess::NormalExit||!match.hasMatch()) result=Result::fail(localized("CoreVersionProbe","The core check did not return a supported Windows x64 Mihomo version (3-second / 8 KiB limit)")); else result.data={{"version",match.captured(1)}}; auto done=std::move(*completion); process->deleteLater(); if (done) done(result); }); timer->start(3000); process->start();
}
}
