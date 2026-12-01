#include "TunnelLogsPage.h"

#include "LogPanel.h"
#include "Route.h"
#include "UiTheme.h"

#include <QVBoxLayout>

namespace banapig {

TunnelLogsPage::TunnelLogsPage(AppController* controller, QWidget* parent)
    : QWidget(parent) {
    setObjectName("tunnelLogsPage");
    setAccessibleName(QStringLiteral("隧道日志页"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(UiTheme::PanelGap);
    panel_ = new LogPanel(controller, WorkspaceArea::Tunnel, this);
    layout->addWidget(panel_, 1);
}

} // namespace banapig