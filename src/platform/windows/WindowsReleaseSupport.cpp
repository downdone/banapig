#include "domain/Types.h"
#include "platform/ProcessMetrics.h"
#include <QDir>
#include <QFileInfo>
#include <windows.h>
banapig::Result terminateTestCore(qint64 pid,const QString& executable) {
    if (!banapig::measurementEnvironment().value("controlled_vm_detected").toBool()) return banapig::Result::fail("Only controlled test VMs are allowed");
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_TERMINATE,FALSE,DWORD(pid)); if (!process) return banapig::Result::fail("Could not open the test core");
    wchar_t path[32768]{}; DWORD length=32768; const bool identified=QueryFullProcessImageNameW(process,0,path,&length) && QFileInfo(QString::fromWCharArray(path)).canonicalFilePath().compare(QFileInfo(executable).canonicalFilePath(),Qt::CaseInsensitive)==0;
    const bool stopped=identified && TerminateProcess(process,99); CloseHandle(process); return stopped?banapig::Result{}:banapig::Result::fail("The test core identity does not match, or it could not be terminated");
}
