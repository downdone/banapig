#include "ProxyTestsPage.h"

#include "UiTheme.h"
#include <QDialog>
#include "WebsiteTestsPage.h"

#include <QVBoxLayout>

namespace banapig {

ProxyTestsPage::ProxyTestsPage(AppController* controller, QWidget* parent)
    : QWidget(parent) {
    setObjectName("proxyTestsPage");
    setAccessibleName(QStringLiteral("网站测试页"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(UiTheme::PanelGap);
    // 测试卡片、结果快照与"离开即取消"都归 WebsiteTestsPage；本页不复制任何测试逻辑。
    tests_ = new WebsiteTestsPage(controller, this);
    layout->addWidget(tests_, 1);
}

void ProxyTestsPage::suggestGroup(const QString& group) {
    if (tests_) tests_->suggestGroup(group);
}

} // namespace banapig