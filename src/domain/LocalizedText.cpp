// CONTRACT owner=domain layer=domain
// invariant: source keys and owned arguments remain separate from rendered text
// forbidden: reverse translation, I/O, logging arguments or holding borrowed string views
// lifecycle: copyable value; rendering reads the currently installed Qt translator
// tests: translation_tests
// spec: docs/adr/0095-qt-internationalization.md
#include "LocalizedText.h"
#include <QCoreApplication>
#include <QMap>
#include <QRegularExpression>
namespace banapig {
LocalizedText LocalizedText::literal(QString value) { LocalizedText result;result.literal_=std::move(value);return result; }
LocalizedText LocalizedText::source(const char* context,const char* value) { LocalizedText result;result.context_=context;result.source_=value;return result; }
LocalizedText LocalizedText::arg(QString value) const { return arg(literal(std::move(value))); }
LocalizedText LocalizedText::arg(LocalizedText value) const { auto result=*this;result.arguments_.append(std::move(value));return result; }
QString LocalizedText::render() const { return format(true); }
// Diagnostics still sanitize the result; literal user or external arguments are never reverse-translated.
QString LocalizedText::renderEnglish() const { return format(false); }
QString LocalizedText::format(bool translated) const {
    auto result=context_.isEmpty()?literal_:translated?QCoreApplication::translate(context_.constData(),source_.constData()):QString::fromUtf8(source_);
    if(arguments_.isEmpty())return result;
    // Replace source spans in one pass: percent sequences in user data are never reparsed.
    static const QRegularExpression placeholder("%L?([1-9][0-9]?)");
    QMap<int,QString> replacements;auto matches=placeholder.globalMatch(result);
    while(matches.hasNext())replacements.insert(matches.next().captured(1).toInt(),{});
    int argument=0;
    for(auto it=replacements.begin();it!=replacements.end()&&argument<arguments_.size();++it)
        it.value()=arguments_.at(argument++).format(translated);
    QString output;qsizetype offset=0;matches=placeholder.globalMatch(result);
    while(matches.hasNext()) {
        const auto match=matches.next();const int slot=match.captured(1).toInt();
        const int position=std::distance(replacements.cbegin(),replacements.constFind(slot));
        output+=QStringView(result).mid(offset,match.capturedStart()-offset);
        output+=position<arguments_.size()?replacements.value(slot):match.captured();
        offset=match.capturedEnd();
    }
    return output+QStringView(result).mid(offset);
}
}
