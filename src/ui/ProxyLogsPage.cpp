#include "UiText.h"
#include <QCoreApplication>
#include "ProxyLogsPage.h"

#include "LogPanel.h"
#include "Route.h"
#include "UiTheme.h"

#include <QVBoxLayout>

namespace banapig {

ProxyLogsPage::ProxyLogsPage(AppController* controller, QWidget* parent)
    : QWidget(parent) {
    setObjectName("proxyLogsPage");
    UiText::set(this,"accessibleName",localized("ProxyLogsPage","Proxy log page"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(UiTheme::PanelGap);
    panel_ = new LogPanel(controller, WorkspaceArea::Proxy, this);
    layout->addWidget(panel_, 1);
}

} // namespace banapig