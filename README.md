<img src="docs/design/banapig-assets/banapig-icon-256.png" width="64" height="64" alt="Banapig">

Banapig 0.1.0 · 香蕉猪 VI。全新独立身份，不迁移旧品牌安装或配置。

# Banapig / 蕉小猪

Windows x64 双链路网络助手。在同一个窗口管理 mihomo 代理与 WireGuard 分流隧道，查看运行事实、节点、配置、连接、网站响应和日志。支持托盘、加密备份及按需安装的 Windows TUN 服务。

[下载预发布](https://github.com/downdone/banapig/releases) · [详细使用指南](docs/getting-started.md) · [文档导航](docs/README.md)

## 开始使用

1. 下载 Windows x64 EXE 安装程序（NSIS），或完整解压便携 ZIP 后运行 `Banapig.exe`。
2. 在「配置」导入订阅 URL 或本地 YAML，点击新配置的「使用」。
3. 进入「代理 / 运行」选择节点，按需开启代理。

升级、备份与故障处理见[使用指南](docs/getting-started.md)。版本与正式发行资格见[项目状态](docs/project-status.md)，平台能力及实际覆盖见[兼容矩阵](docs/compatibility-matrix.md)。

## 开发与许可

项目使用 C++20 和 Qt 6 Widgets。依赖版本、来源及哈希由 [依赖锁定清单](dependencies.lock.json) 维护。[构建、测试与打包](docs/development/build.md) · [架构](docs/architecture.md) · [变更记录](CHANGELOG.md)

Banapig 采用 [GPL-3.0-or-later](LICENSE)，组件与资源的许可及署名见[第三方清单](licenses/README.md)。

Banapig is an independent third-party client with no affiliation with Clash or MetaCubeX.
