// CONTRACT owner=platform layer=platform
// invariant: native writes are observed after commit and protected state uses user security
// forbidden: reporting success without readback or logging decrypted values
// lifecycle: native handles are scoped; ownership is returned through platform contracts
// tests: engine, service_tests
// spec: docs/architecture.md
#include "platform/PlatformServices.h"
#include "ProtocolRegistry.h"
#include "TunNative.h"
#include <QDir>
#include <QMutex>
#include <QMutexLocker>
#include <winsock2.h>
#include <windows.h>
#include <wininet.h>
#include <wincrypt.h>
#include <sddl.h>
#include <aclapi.h>
#include <vector>
#include <iphlpapi.h>

namespace banapig {
namespace {
Result winError(const QString& action) {
    return Result::fail(action + QString(" (Windows %1)").arg(GetLastError()));
}
const wchar_t* wide(const QString& s) { return reinterpret_cast<const wchar_t*>(s.utf16()); }
class WindowsServices final : public PlatformServices {
    QString runKey_,protocolKey_;
    bool installerTest_=false;
    HANDLE job_ = nullptr;
    QMutex jobMutex_;
public:
    explicit WindowsServices(bool installerTest=false)
        :runKey_(installerTest?"Software\\BanapigInstallerIntegration-test\\Run":"Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
         protocolKey_(installerTest?"Software\\BanapigInstallerIntegration-test\\Protocol":"Software\\Classes\\banapig"),installerTest_(installerTest) {}
    Result tunServiceInfo(bool start) override { if(installerTest_)return {true,{},{{"installed",false},{"running",false}}};return tunNative::info(start); }
    Result manageTunService(bool install,const QString& helper) override { return tunNative::manage(install,helper); }
    Result repairTunService(const QString& helper) override { return tunNative::repair(helper); }
    Result networkInterfaces() override { return tunNative::networkInterfaces(); }
    Result verifyTunServer(qintptr handle) override { return tunNative::verifyServer(handle); }
    TunPipeOpen openTunPipe(const QString& name) override { return tunNative::openPipe(name); }
    Result readUrlProtocol(const QString& exe) override { return readProtocolRegistry(protocolKey_,exe); }
    Result setUrlProtocol(bool enabled,const QString& exe) override { return writeProtocolRegistry(protocolKey_,exe,enabled); }
    ~WindowsServices() override { if (job_) CloseHandle(job_); }
    Result readProxy() override {
        INTERNET_PER_CONN_OPTIONW options[4]{};
        options[0].dwOption = INTERNET_PER_CONN_FLAGS;
        options[1].dwOption = INTERNET_PER_CONN_PROXY_SERVER;
        options[2].dwOption = INTERNET_PER_CONN_PROXY_BYPASS;
        options[3].dwOption = INTERNET_PER_CONN_AUTOCONFIG_URL;
        INTERNET_PER_CONN_OPTION_LISTW list{};
        list.dwSize = sizeof(list); list.dwOptionCount = 4; list.pOptions = options;
        DWORD size = sizeof(list);
        if (!InternetQueryOptionW(nullptr, INTERNET_OPTION_PER_CONNECTION_OPTION, &list, &size)) return winError("Could not read the system proxy");
        QJsonObject snapshot{{"flags", static_cast<int>(options[0].Value.dwValue)}};
        const char* keys[] = {"", "server", "bypass", "pac"};
        for (int i = 1; i < 4; ++i) {
            snapshot[keys[i]] = options[i].Value.pszValue ? QString::fromWCharArray(options[i].Value.pszValue) : QString();
            if (options[i].Value.pszValue) GlobalFree(options[i].Value.pszValue);
        }
        return {true, {}, snapshot};
    }
    Result writeProxy(const QJsonObject& snapshot) override {
        if (!snapshot.contains("flags") || !snapshot.contains("server") || !snapshot.contains("pac") || !snapshot.contains("bypass"))
            return Result::fail("The proxy snapshot fields are incomplete");
        QString server = snapshot.value("server").toString(), bypass = snapshot.value("bypass").toString(), pac = snapshot.value("pac").toString();
        INTERNET_PER_CONN_OPTIONW options[4]{};
        options[0].dwOption = INTERNET_PER_CONN_FLAGS; options[0].Value.dwValue = snapshot.value("flags").toInt();
        options[1].dwOption = INTERNET_PER_CONN_PROXY_SERVER; options[1].Value.pszValue = const_cast<wchar_t*>(wide(server));
        options[2].dwOption = INTERNET_PER_CONN_PROXY_BYPASS; options[2].Value.pszValue = const_cast<wchar_t*>(wide(bypass));
        options[3].dwOption = INTERNET_PER_CONN_AUTOCONFIG_URL; options[3].Value.pszValue = const_cast<wchar_t*>(wide(pac));
        INTERNET_PER_CONN_OPTION_LISTW list{};
        list.dwSize = sizeof(list); list.dwOptionCount = 4; list.pOptions = options;
        if (!InternetSetOptionW(nullptr, INTERNET_OPTION_PER_CONNECTION_OPTION, &list, sizeof(list))) return winError("Could not write the system proxy");
        if (!InternetSetOptionW(nullptr, INTERNET_OPTION_SETTINGS_CHANGED, nullptr, 0) ||
            !InternetSetOptionW(nullptr, INTERNET_OPTION_REFRESH, nullptr, 0)) return winError("Could not refresh the system proxy");
        return {};
    }
    QJsonObject proxyTarget(int port) const override {
        return {{"flags", PROXY_TYPE_DIRECT | PROXY_TYPE_PROXY}, {"server", QString("127.0.0.1:%1").arg(port)},
            {"bypass", "localhost;127.*;[::1];<local>"}, {"pac", ""}};
    }
    bool proxyEnabled(const QJsonObject& o) const override {
        return (o.value("flags").toInt() & (PROXY_TYPE_PROXY | PROXY_TYPE_AUTO_PROXY_URL | PROXY_TYPE_AUTO_DETECT)) != 0;
    }
    Result readAutoStart(const QString& executable) override {
        HKEY key = nullptr;
        LONG status = RegOpenKeyExW(HKEY_CURRENT_USER, wide(runKey_), 0, KEY_QUERY_VALUE, &key);
        if (status == ERROR_FILE_NOT_FOUND) return {true, {}, {{"enabled", false}}};
        if (status != ERROR_SUCCESS) return Result::fail(QString("Could not read login startup (%1)").arg(status));
        DWORD type = 0, size = 0;
        status = RegQueryValueExW(key, L"Banapig", nullptr, &type, nullptr, &size);
        if (status == ERROR_FILE_NOT_FOUND) { RegCloseKey(key); return {true, {}, {{"enabled", false}}}; }
        if (status != ERROR_SUCCESS || type != REG_SZ || size > 32768) { RegCloseKey(key); return Result::fail("The login startup entry is unreadable"); }
        std::vector<wchar_t> buffer(size / sizeof(wchar_t) + 1);
        status = RegQueryValueExW(key, L"Banapig", nullptr, &type, reinterpret_cast<BYTE*>(buffer.data()), &size);
        RegCloseKey(key);
        if (status != ERROR_SUCCESS) return Result::fail("Could not read the login startup value");
        const QString expected = QString("\"%1\" --silent").arg(QDir::toNativeSeparators(executable));
        const QString actual = QString::fromWCharArray(buffer.data());
        return {true, {}, {{"enabled", actual.compare(expected, Qt::CaseInsensitive) == 0}, {"conflict", actual.compare(expected, Qt::CaseInsensitive) != 0}}};
    }
    Result autoStart(bool enabled, const QString& executable) override {
        auto existing = readAutoStart(executable);
        if (!existing.ok || existing.data.value("conflict").toBool()) return Result::fail("The login startup entry conflicts with another value; it was not overwritten");
        HKEY key = nullptr;
        LONG status = RegCreateKeyExW(HKEY_CURRENT_USER, wide(runKey_), 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr);
        if (status != ERROR_SUCCESS) return Result::fail(QString("Could not open the login startup key (%1)").arg(status));
        QString command = QString("\"%1\" --silent").arg(QDir::toNativeSeparators(executable));
        status = enabled ? RegSetValueExW(key, L"Banapig", 0, REG_SZ, reinterpret_cast<const BYTE*>(command.utf16()), (command.size() + 1) * sizeof(wchar_t))
                         : RegDeleteValueW(key, L"Banapig");
        RegCloseKey(key);
        if (status != ERROR_SUCCESS && !(status == ERROR_FILE_NOT_FOUND && !enabled)) return Result::fail(QString("Could not set login startup (%1)").arg(status));
        const auto observed = readAutoStart(executable);
        if (!observed.ok || observed.data.value("enabled").toBool() != enabled) return Result::fail("Login startup readback does not match");
        return {};
    }
    Result seal(const QByteArray& plain, QByteArray& encrypted) override {
        DATA_BLOB input{static_cast<DWORD>(plain.size()), reinterpret_cast<BYTE*>(const_cast<char*>(plain.data()))}, output{};
        if (!CryptProtectData(&input, L"Banapig", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)) return winError("Secret encryption failed");
        encrypted = QByteArray(reinterpret_cast<char*>(output.pbData), output.cbData); LocalFree(output.pbData); return {};
    }
    Result open(const QByteArray& encrypted, QByteArray& plain) override {
        DATA_BLOB input{static_cast<DWORD>(encrypted.size()), reinterpret_cast<BYTE*>(const_cast<char*>(encrypted.data()))}, output{};
        if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output)) return winError("Secret decryption failed");
        plain = QByteArray(reinterpret_cast<char*>(output.pbData), output.cbData); LocalFree(output.pbData); return {};
    }
    Result secureDirectory(const QString& path) override {
        if (!QDir().mkpath(path)) return Result::fail("Could not create the private data directory");
        HANDLE token = nullptr;
        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return winError("Could not read the user identity");
        DWORD size = 0; GetTokenInformation(token, TokenUser, nullptr, 0, &size);
        std::vector<BYTE> buffer(size);
        const bool queried = GetTokenInformation(token, TokenUser, buffer.data(), size, &size);
        CloseHandle(token);
        if (!queried) return winError("Could not read the user SID");
        LPWSTR sid = nullptr;
        if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buffer.data())->User.Sid, &sid)) return winError("Could not convert the user SID");
        const QString descriptor = QString("D:P(A;OICI;FA;;;%1)(A;OICI;FA;;;SY)").arg(QString::fromWCharArray(sid));
        LocalFree(sid);
        PSECURITY_DESCRIPTOR sd = nullptr;
        if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(wide(descriptor), SDDL_REVISION_1, &sd, nullptr)) return winError("Could not create the directory ACL");
        PACL dacl = nullptr; BOOL present = false, defaulted = false;
        GetSecurityDescriptorDacl(sd, &present, &dacl, &defaulted);
        const DWORD status = SetNamedSecurityInfoW(const_cast<wchar_t*>(wide(QDir::toNativeSeparators(path))), SE_FILE_OBJECT,
            DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr, dacl, nullptr);
        LocalFree(sd);
        return status == ERROR_SUCCESS ? Result{} : Result::fail(QString("Could not set the directory ACL (%1)").arg(status));
    }
    Result attachChild(qint64 pid) override {
        QMutexLocker locker(&jobMutex_);
        if (!job_) {
            job_ = CreateJobObjectW(nullptr, nullptr);
            if (!job_) return winError("Could not create the child-process Job");
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
            limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if (!SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) return winError("Could not configure the Job");
        }
        HANDLE child = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
        if (!child) return winError("Could not open the core process");
        const BOOL assigned = AssignProcessToJobObject(job_, child);
        const DWORD error = GetLastError(); CloseHandle(child);
        return assigned ? Result{} : Result::fail(QString("Could not attach the core Job (%1)").arg(error));
    }
    Result ownsTcpPort(qint64 pid, int port) override {
        DWORD size = 0;
        DWORD status=GetExtendedTcpTable(nullptr,&size,FALSE,AF_INET,TCP_TABLE_OWNER_PID_LISTENER,0);
        std::vector<BYTE> buffer;
        // The listener table can grow between calls. Access denied must still fail closed.
        for (int attempt=0;status==ERROR_INSUFFICIENT_BUFFER&&size>0&&size<=8*1024*1024&&attempt<3;++attempt) {
            buffer.resize(size);
            status=GetExtendedTcpTable(buffer.data(),&size,FALSE,AF_INET,TCP_TABLE_OWNER_PID_LISTENER,0);
        }
        if (status!=NO_ERROR||buffer.size()<sizeof(DWORD))
            return Result::fail(QString("Could not verify the core listening port identity (Windows %1)").arg(status));
        const auto* table = reinterpret_cast<MIB_TCPTABLE_OWNER_PID*>(buffer.data());
        bool owned = false;
        for (DWORD i = 0; i < table->dwNumEntries; ++i) {
            const auto& row = table->table[i];
            const int rowPort = ((row.dwLocalPort & 0xff) << 8) | ((row.dwLocalPort >> 8) & 0xff);
            if (rowPort == port && row.dwOwningPid == static_cast<DWORD>(pid)) { owned = true; break; }
        }
        return {true, {}, {{"owned", owned}}};
    }
};
}
std::shared_ptr<PlatformServices> createPlatformServices() { return std::make_shared<WindowsServices>(); }
std::shared_ptr<PlatformServices> createInstallerPlatformServices(bool testProduct) { return std::make_shared<WindowsServices>(testProduct); }
}
