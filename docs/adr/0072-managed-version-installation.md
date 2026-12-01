# ADR0072：当前用户安装与分版本在线更新

状态：已接受（2026-12-01用户明确要求）。安装版取代U18仅下载候选；旧便携兼容。选择原生静态bootstrap＋Qt客户端＋Windows内置MSI/CAB工具，无常驻更新服务，不覆盖运行EXE/DLL。原子pending/active/previous/trial，健康确认前失败回退；数据不随程序回滚，旧目录不自动清理。

Inno编译器静默安装被自动审批拒绝，改为系统现有MSI/CAB作者工具，不绕过被拒安装。MSI当前用户，不自动配置网络、自启、协议或权限服务。固定GitHub Release assets的HTTPS、精确命名、大小及SHA256；Actions临时artifact不作为更新源。根协议v1，未来不兼容bootstrap需安装器更新。

完整七阶段、所有权、协议、UI和安全由[安装更新设计](../design/managed-installation-update.md)拥有。参考[GitHub资产API](https://docs.github.com/en/rest/releases/assets)、[Windows Installer](https://learn.microsoft.com/en-us/windows/win32/msi/windows-installer-portal)。不改原始规格或既有权限边界。
