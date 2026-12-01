#include "ProxyLogsPage.h"

#include "LogPanel.h"
#include "Route.h"
#include "UiTheme.h"

#include <QVBoxLayout>

namespace banapig {

ProxyLogsPage::ProxyLogsPage(AppController* controller, QWidget* parent)
    : QWidget(parent) {
    setObjectName("proxyLogsPage");
    setAccessibleName(QStringLiteral("代理日志页"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(UiTheme::PanelGap);
    panel_ = new LogPanel(controller, WorkspaceArea::Proxy, this);
    layout->addWidget(panel_, 1);
}

} // namespace banapig