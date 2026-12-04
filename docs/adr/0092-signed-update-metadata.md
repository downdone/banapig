# ADR0092：独立发布签名信任根

状态：接受，2026-12-04；实施和验证中。用户明确选择独立Banapig密钥，由GitHub Actions Secret托管私钥，客户端只包含公钥。取代单靠GitHub digest认证更新来源的边界，保留原ZIP、版本事务和文件校验。

| 阶段 | 决定与交付 |
|---|---|
| 功能定义 | 每次发现新版后先验证发布元数据签名，再允许下载；身份、渠道、版本、平台、大小和摘要都必须匹配。每日检查仍静默，人工失败原位给出重试/发布页路径 |
| 选型 | 适配Daymark的P-256/SHA-256/P1363域分离思想；Windows使用CNG，构建签名使用.NET ECDsa，不复制SDK、DataABI、密钥或JSON库；其它平台明确Unsupported |
| 架构 | AppUpdateSource拥有固定GitHub请求与代次；SignedUpdateMetadata拥有有界协议和编译时信任根；platform/UpdateSignature只做密码学验签；Controller继续唯一拥有候选发布 |
| 模块 | 先定义平台验签函数及可注入函数替身；独立协议模块返回验证结果，不扩散动态JSON；资源公钥由CMake生成编译常量，签名工具读取同一公钥资源 |
| 协议 | Banapig-版本-update.json原字节最多64KiB；同名.sig最多4KiB。信封format=1、algorithm=ecdsa-p256-sha256-p1363、key_id、base64签名64字节；签名输入Banapig.UpdateManifest.v1加NUL加原字节。manifest固定format/repository/tag/version/channel/platform及两项assets(name/bytes/sha256)，拒绝未知/缺失字段、重复资产、错平台/渠道/版本或摘要不符 |
| 接口 | check先取Release再顺序取manifest/signature，校验后才发布release_；所有阶段可取消，迟到不回调。download还保留GitHub摘要/大小；旧客户端继续按原协议，新客户端对未签名新版拒绝，无降级回退 |
| 安全 | 私钥仅Secret及当次本机受账户DPAPI保护的临时签名材料，禁止源码/包/日志/命令行明文；CI仅Release/人工发布步骤注入Secret，PR/普通push无签名权限；未知key拒绝。轮换先发布包含新旧公钥的受旧根签名客户端，再切签名方，最后显式新版本撤旧根；不能从网络接受新信任根 |

发行需同时上传manifest及签名并校验远端摘要；二者缺失不允许宣布签名链闭环。现有0.1.8不覆盖，也不追溯宣称已签名。旧客户端引导升级到首次内置根的新版本仍依赖既有GitHub/TLS信任。此签名不是Windows Authenticode，不消除SmartScreen或干净机/长期资格缺口。

验收：真实CNG正确/改字节/错域/错key、错manifest身份/资产/边界，跨阶段取消和迟到；签名工具与客户端交叉验证、缺Secret失败、发布附件完整性，实际签名新Release另记。

来源：[Microsoft CNG导入公钥](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptimportkeypair)、[验签](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptverifysignature)。
