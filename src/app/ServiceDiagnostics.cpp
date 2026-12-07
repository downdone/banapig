#include "domain/LocalizedText.h"
#include "ServiceDiagnostics.h"
#include <QJsonDocument>
#include <QRegularExpression>
namespace banapig {
QList<ServiceTarget> serviceTargets() { return {{"chatgpt","ChatGPT",QUrl("https://api.openai.com/compliance/cookie_requirements")},{"youtube","YouTube Premium",QUrl("https://www.youtube.com/premium?hl=en")},{"netflix","Netflix",QUrl("https://www.netflix.com/title/70143836")},{"claude","Claude",QUrl("https://claude.ai/cdn-cgi/trace")},{"gemini","Gemini",QUrl("https://gemini.google.com/")}}; }
QJsonObject analyzeService(const QString& id,int status,const QByteArray& body,const QUrl& redirect,LocalizedText* evidence) {
    QJsonObject result{{"state","unknown"}};
    const auto explain=[&](LocalizedText message){if(evidence)*evidence=message;result["evidence"]=message.render();};
    explain(localized("ServiceDiagnostics","HTTP %1: insufficient service evidence").arg(status));
    if (body.size()>2*1024*1024) { explain(localized("ServiceDiagnostics","Response exceeds the diagnostic limit")); return result; }
    const auto text=QString::fromUtf8(body), lower=text.toLower();
    if (lower.contains("cf-chl-")||lower.contains("captcha")||lower.contains("verify you are human")) { explain(localized("ServiceDiagnostics","Human verification prevents determining service availability")); return result; }
    const auto blocked=[&](LocalizedText reason) { result["state"]="restricted";explain(std::move(reason)); };
    const auto supported=[&](LocalizedText reason) { result["state"]="supported";explain(localized("ServiceDiagnostics","%1; heuristic only, sign-in, account access and playback were not verified").arg(std::move(reason))); };
    if (id=="chatgpt") {
        const auto object=QJsonDocument::fromJson(body).object(); const auto code=object.value("error").toObject().value("code").toString();
        if (code.startsWith("unsupported_country")) blocked(localized("ServiceDiagnostics","The OpenAI API explicitly returned an unsupported country or region code"));
        else if (status==200&&object.contains("cookie_policy")&&!object.value("cookie_policy").isNull()) supported(localized("ServiceDiagnostics","The regional compliance endpoint returned the expected cookie_policy field"));
        const auto country=object.value("country").toString().toUpper(); if (QRegularExpression("^[A-Z]{2}$").match(country).hasMatch()) result["region"]=country;
    } else if (id=="youtube") {
        if (lower.contains("premium is not available in your country")||lower.contains("premium is not available in your region")) blocked(localized("ServiceDiagnostics","The Premium page explicitly reports regional unavailability"));
        else if (status==200&&QRegularExpression("\"browseid\"\\s*:\\s*\"spunlimited\"").match(lower).hasMatch()&&lower.contains("ad-free")) supported(localized("ServiceDiagnostics","The Premium subscription page contains both SPunlimited and ad-free markers"));
        const auto match=QRegularExpression("\"(?:gl|countrycode|country_code)\"\\s*:\\s*\"([a-z]{2})\"").match(lower); if (match.hasMatch()) result["region"]=match.captured(1).toUpper();
    } else if (id=="netflix") {
        if (lower.contains("not available in your country")||lower.contains("not available in your region")) blocked(localized("ServiceDiagnostics","The Netflix page explicitly reports regional unavailability"));
        else if (lower.contains("m7111-5059")||lower.contains("you seem to be using an unblocker or proxy")) blocked(localized("ServiceDiagnostics","The Netflix page reports a proxy or unblocker restriction"));
        else if (status==200&&QRegularExpression("\"isplayable\"\\s*:\\s*true").match(lower).hasMatch()) supported(localized("ServiceDiagnostics","The target content returned the isPlayable marker"));
    } else if (id=="claude") {
        if (redirect.host()=="claude.ai"&&redirect.path().contains("unsupported-country")) blocked(localized("ServiceDiagnostics","Claude redirected to an unsupported region page"));
        else if (lower.contains("claude is not available in your region")||lower.contains("claude is not available in your country")) blocked(localized("ServiceDiagnostics","The Claude page explicitly reports regional unavailability"));
        const auto match=QRegularExpression("(?:^|\\n)loc=([A-Z]{2})(?:\\r?\\n|$)").match(text); if (match.hasMatch()) { result["region"]=match.captured(1); if (result.value("state")=="unknown") explain(localized("ServiceDiagnostics","Only the edge location was obtained; this does not establish Claude regional support")); }
    } else if (id=="gemini") {
        if (lower.contains("gemini isn't currently supported in your country")||lower.contains("gemini is not available in your country")) blocked(localized("ServiceDiagnostics","The Gemini page explicitly reports regional unavailability"));
        else if (status==200&&lower.contains("bard-sidenav")&&lower.contains("gemini")) supported(localized("ServiceDiagnostics","The Gemini application shell marker was observed"));
    }
    return result;
}
}
