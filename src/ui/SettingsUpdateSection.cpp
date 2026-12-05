#include "SettingsUpdateSection.h"
#include "AppUpdateDialog.h"
#include "InlineTaskSection.h"
#include "SettingsDisclosure.h"
#include "UiTheme.h"
#include <QLabel>
#include <QVBoxLayout>
namespace banapig {
SettingsUpdateSection::SettingsUpdateSection(AppController* controller,QWidget* parent)
    :SettingsGroup("更新与版本",parent) {
    setObjectName("settingsUpdateSection");
    auto* version=new QLabel(QStringLiteral("Banapig " BANAPIG_VERSION));
    version->setObjectName("aboutVersion");version->setTextFormat(Qt::PlainText);
    version->setAccessibleName("当前应用版本");body()->addWidget(version);
    auto* update=new InlineTaskSection("应用更新","app-update",[controller,this]{return new AppUpdateDialog(controller,this);},false,this);
    body()->addWidget(update);
    auto* license=new SettingsDisclosure("许可信息",UiIcons::Glyph::Info,this);
    auto* detail=new QLabel(QStringLiteral("GPL-3.0-or-later · Qt " QT_VERSION_STR "\n第三方许可随发行包提供：licenses/README.md"));
    detail->setTextFormat(Qt::PlainText);detail->setWordWrap(true);
    UiTheme::applyTextRole(detail,UiTheme::TextRole::Caption);detail->setProperty("secondary",true);
    license->body()->addWidget(detail);body()->addWidget(license);
}
}
