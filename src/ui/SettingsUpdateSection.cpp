#include <QCoreApplication>
#include "SettingsUpdateSection.h"
#include "common/TranslationScope.h"
#include "AppUpdateDialog.h"
#include "InlineTaskSection.h"
#include "SettingsDisclosure.h"
#include "UiTheme.h"
#include <QLabel>
#include <QVBoxLayout>
namespace banapig {
SettingsUpdateSection::SettingsUpdateSection(AppController* controller,QWidget* parent)
    :SettingsGroup(QCoreApplication::translate("Settings","Updates and version"),parent) {
    setObjectName("settingsUpdateSection");
    auto* version=new QLabel(QStringLiteral("Banapig " BANAPIG_VERSION));
    version->setObjectName("aboutVersion");version->setTextFormat(Qt::PlainText);
    version->setAccessibleName(QCoreApplication::translate("Settings","Current application version"));body()->addWidget(version);
    auto* update=new InlineTaskSection(QCoreApplication::translate("Settings","Application update"),"app-update",[controller,this]{return new AppUpdateDialog(controller,this);},false,this);
    body()->addWidget(update);
    auto* license=new SettingsDisclosure(QCoreApplication::translate("Settings","License information"),UiIcons::Glyph::Info,this);
    auto* detail=new QLabel(QCoreApplication::translate("Settings","GPL-3.0-or-later · Qt %1\nThird-party licenses: licenses/README.md").arg(QT_VERSION_STR));
    detail->setTextFormat(Qt::PlainText);detail->setWordWrap(true);
    UiTheme::applyTextRole(detail,UiTheme::TextRole::Caption);detail->setProperty("secondary",true);
    license->body()->addWidget(detail);body()->addWidget(license);
    auto* language=new TranslationScope(this);language->bind(this,[this,version,license,detail]{
        setTitle(QCoreApplication::translate("Settings","Updates and version"));version->setAccessibleName(QCoreApplication::translate("Settings","Current application version"));license->setTitle(QCoreApplication::translate("Settings","License information"));
        detail->setText(QCoreApplication::translate("Settings","GPL-3.0-or-later · Qt %1\nThird-party licenses: licenses/README.md").arg(QT_VERSION_STR));
    });
}
}
