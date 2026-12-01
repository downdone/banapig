#pragma once
#include <QWidget>

namespace banapig {
class AppController;
class WebsiteTestsPage;

// CONTRACT owner=ui layer=ui
// invariant: 本页只是网站测试组件的独立宿主；测试的启动/取消仍由 WebsiteTestsPage + 控制器负责
// forbidden: 在本页复制测试卡片/结果模型；在离开后保留运行中的测试
// lifecycle: 随 MainWindow 构造/销毁；离开页面即取消（PageServices testsPageLeft）
// tests: website_tests
// spec: docs/design/workspace-pages-plan.md

// 代理工作区 · 网站测试页（W3）：复用既有 WebsiteTestsPage，作为独立视图承载旧入口 7 / data:tests。
class ProxyTestsPage final : public QWidget {
    Q_OBJECT
public:
    explicit ProxyTestsPage(AppController* controller, QWidget* parent = nullptr);
    WebsiteTestsPage* tests() const { return tests_; }
    void suggestGroup(const QString& group);

private:
    WebsiteTestsPage* tests_;
};

} // namespace banapig