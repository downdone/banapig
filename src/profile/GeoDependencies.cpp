// CONTRACT owner=profile layer=profile
// invariant: only unpublished candidate Geo leaves are staged; existing snapshots are never overwritten
// forbidden: log YAML/URLs, follow links, escape work, or write active/default snapshots
// lifecycle: worker-only bounded YAML/file work; Controller retains candidate identity and commit ownership
// tests: geo_dependency_tests
// spec: docs/design/banapig-ui-ux-program.md
#include <QCoreApplication>
#include "GeoDependencies.h"
#include "common/AtomicFile.h"
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QRegularExpression>
#include <stdexcept>
#include <yaml-cpp/yaml.h>
namespace banapig {
namespace {
constexpr qint64 FileBudget=128*1024*1024,ParseBudget=32*1024*1024;
const QStringList Leaves{"geosite.dat","geoip.dat","geoip.metadb","asn.mmdb"};
bool regular(const QFileInfo& file) {return file.isFile()&&!file.isSymLink()&&file.size()>0&&file.size()<=FileBudget;}
bool safePath(const QString& path) {
    QFileInfo file(path);
    for(;;){if(file.isSymLink()||file.isJunction())return false;const auto parent=file.absoluteDir().absolutePath();if(parent==file.absoluteFilePath())break;file.setFile(parent);}
    return true;
}
bool workValid(const QString& work) {const QFileInfo file(work);return file.isDir()&&safePath(work)&&!file.canonicalFilePath().isEmpty();}
struct Scan {
    bool site=false,ip=false,asn=false;int nodes=0;
    void scalar(const QString& text) {
        const auto value=text.trimmed().toLower();
        static const QRegularExpression siteRule("(?:^|[,(])geosite[,:]"),ipRule("(?:^|[,(])geoip,([^,)]+)"),asnRule("(?:^|[,(])ip-asn,");
        site|=siteRule.match(value).hasMatch();
        ip|=value.startsWith("geoip:");auto matches=ipRule.globalMatch(value);while(matches.hasNext())ip|=matches.next().captured(1)!="private";
        asn|=asnRule.match(value).hasMatch();
    }
    bool visit(const YAML::Node& node,int depth=0) {
        if(depth>64||++nodes>65536)return false;
        if(node.IsScalar())scalar(QString::fromStdString(node.Scalar()));
        else if(node.IsSequence()){for(const auto& child:node)if(!visit(child,depth+1))return false;}
        else if(node.IsMap()){for(const auto& item:node)if(!visit(item.first,depth+1)||!visit(item.second,depth+1))return false;}
        return true;
    }
};
}
GeoDependencyPlan planGeoDependencies(const QString& configPath,const QString& workPath) {
    const auto fail=[](const QString& error){return GeoDependencyPlan{Result::fail(error),{}};};
    if(!workValid(workPath)||QFileInfo(configPath).isSymLink()||QFileInfo(configPath).canonicalPath()!=QFileInfo(workPath).canonicalFilePath())return fail("Invalid Geo candidate directory");
    QByteArray bytes;auto read=readFile(configPath,bytes,8*1024*1024);if(!read.ok)return {read,{}};
    try {
        const auto config=YAML::Load(bytes.toStdString());Scan scan;if(!scan.visit(config))return fail("Geo configuration parsing exceeds the depth or node budget");
        qint64 parsed=bytes.size();const auto providers=config["rule-providers"];
        if(providers&&providers.IsMap())for(const auto& item:providers) {
            const auto provider=item.second;if(provider["behavior"].as<std::string>("")!="classical")continue;
            const auto path=QString::fromStdString(provider["path"].as<std::string>(""));const QFileInfo file(QDir(workPath).filePath(path));
            const auto root=QFileInfo(workPath).canonicalFilePath()+'/';
            if(path.isEmpty()||!safePath(file.absoluteFilePath())||!file.canonicalFilePath().startsWith(root,Qt::CaseInsensitive))return fail("Invalid Geo rule source path");
            read=readFile(file.absoluteFilePath(),bytes,8*1024*1024);if(!read.ok)return {read,{}};
            parsed+=bytes.size();if(parsed>ParseBudget)return fail("Geo rule source parsing exceeds the size budget");
            if(provider["format"].as<std::string>("yaml")=="text") {
                for(const auto& line:QString::fromUtf8(bytes).split('\n')){if(++scan.nodes>65536)return fail("The Geo rule source exceeds the node budget");scan.scalar(line);}
            } else if(!scan.visit(YAML::Load(bytes.toStdString())))return fail("The Geo rule source exceeds the parsing budget");
        }
        const auto dns=config["dns"];
        if(dns&&dns.IsMap()&&dns["fallback"]&&dns["fallback"].size()>0) {
            const auto filter=dns["fallback-filter"];scan.ip|=!filter||!filter["geoip"]||filter["geoip"].as<bool>();
            if(filter&&filter["geosite"]&&filter["geosite"].size()>0)scan.site=true;
        }
        const bool dat=config["geodata-mode"].as<bool>(false);
        const auto custom=config["geox-url"];QVector<GeoDependency> needed;
        const auto require=[&](bool used,const QString& name,const char* kind,const QString& defaultFile) {
            if(!used)return;
            const QStringList aliases=kind==QString("mmdb")?QStringList{"country.mmdb","geoip.db","geoip.metadb"}:QStringList{name};
            for(const auto& file:QDir(workPath).entryInfoList(QDir::Files|QDir::System))if(aliases.contains(file.fileName().toLower())) {
                if(regular(file))return;
                throw std::runtime_error("invalid snapshot");
            }
            const auto value=custom&&custom.IsMap()?custom[kind]:YAML::Node();
            const QUrl url(value.IsScalar()?QString::fromStdString(value.as<std::string>()):"https://github.com/MetaCubeX/meta-rules-dat/releases/download/latest/"+defaultFile);
            if((value.IsDefined()&&!value.IsNull()&&!value.IsScalar())||!url.isValid()||!QStringList{"http","https"}.contains(url.scheme())||url.host().isEmpty()||!url.userInfo().isEmpty()||url.hasFragment())throw std::runtime_error("invalid source");
            needed.append({name,url});
        };
        require(scan.site,"geosite.dat","geosite","geosite.dat");
        require(scan.ip,dat?"geoip.dat":"geoip.metadb",dat?"geoip":"mmdb",dat?"geoip.dat":"geoip.metadb");
        require(scan.asn,"asn.mmdb","asn","GeoLite2-ASN.mmdb");
        return {{},needed};
    } catch(const YAML::Exception&){return fail(QCoreApplication::translate("GeoDependencies","Could not parse Geo dependencies; check the profile or rule source"));}
      catch(const std::exception&){return fail(QCoreApplication::translate("GeoDependencies","Invalid Geo snapshot or download URL; check the profile"));}
}
Result writeGeoDependency(const QString& workPath,const QString& name,const QByteArray& bytes) {
    if(!workValid(workPath)||!Leaves.contains(name)||bytes.isEmpty()||bytes.size()>FileBudget)return Result::fail("The Geo candidate is invalid or exceeds the size budget");
    const QFileInfo target(QDir(workPath).filePath(name));
    if(target.exists()||target.isSymLink())return Result::fail("The Geo candidate changed; not overwritten");
    return writeAtomic(target.absoluteFilePath(),bytes);
}
}
