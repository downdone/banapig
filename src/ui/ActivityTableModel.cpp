#include "common/Translation.h"
#include <QCoreApplication>
// CONTRACT owner=ui layer=ui
// invariant: stable ordered connection IDs retain indexes; role values preserve display/search/sort semantics
// forbidden: reusing an index across identity changes or formatting unrelated columns for scalar roles
// lifecycle: replace snapshot before notification; reset on identity/order/count changes
// tests: connection_view_tests, connection_return_ui
// spec: docs/architecture.md
#include "ActivityTableModel.h"
#include <QJsonObject>
#include <QStringList>
#include <QDateTime>

namespace banapig {
ActivityTableModel::ActivityTableModel(bool connections,QObject* parent):QAbstractTableModel(parent),connections_(connections) {
    connect(&Translation::instance(),&Translation::languageChanged,this,[this] {
        emit headerDataChanged(Qt::Horizontal,0,columnCount()-1);
        if(!rows_.isEmpty())emit dataChanged(index(0,0),index(rowCount()-1,columnCount()-1),{Qt::DisplayRole,Qt::ToolTipRole,Qt::UserRole+2});
    });
}
QString ActivityTableModel::endpoint(QString address,const QString& port) { if (address.isEmpty()) return "—"; if (port.isEmpty()) return address; if (address.contains(':')&&!address.startsWith('[')) address='['+address+']'; return address+':'+port; }
QString ActivityTableModel::processName(const QJsonObject& metadata) { auto process=metadata.value("process").toString(); if (process.isEmpty()) { process=metadata.value("processPath").toString(); process.replace('\\','/'); process=process.section('/',-1); } return process.isEmpty()?QString("—"):process; }
void ActivityTableModel::setRows(QJsonArray rows) {
    if (rows == rows_) return;
    bool same = rows.size() == rows_.size();
    for (int i = 0; same && i < rows.size(); ++i) same = connections_ && rows[i].toObject().value("id") == rows_[i].toObject().value("id");
    if (same) {
        int first = -1, last = -1;
        for (int i = 0; i < rows.size(); ++i) if (rows[i] != rows_[i]) {
            if (first < 0) first = i;
            last = i;
        }
        rows_ = std::move(rows);
        // One bounding range keeps sparse refresh cheap without flooding dense snapshots with signals.
        if (first >= 0) emit dataChanged(index(first,0), index(last,columnCount()-1));
        return;
    }
    beginResetModel(); rows_ = std::move(rows); endResetModel();
}
QString ActivityTableModel::formatBytes(double value) { QStringList units{"B","KiB","MiB","GiB","TiB"}; int unit=0; value=qMax(0.0,value); while (value>=1024 && unit<units.size()-1) { value/=1024; ++unit; } return QString::number(value,'f',unit?1:0)+" "+units[unit]; }
QVariant ActivityTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (connections_ && orientation == Qt::Horizontal && role == Qt::ToolTipRole) return section == 4 ? QCoreApplication::translate("Connections","Sort by downloaded bytes") : section == 5 ? QCoreApplication::translate("Connections","Sort by download rate; unknown rates are sorted separately") : QCoreApplication::translate("Connections","Click a header to sort; default order restores the order reported by the core");
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) return (connections_ ? QStringList{QCoreApplication::translate("Connections","Target"), QCoreApplication::translate("Connections","Network"), QCoreApplication::translate("Connections","Matched rule"), QCoreApplication::translate("Connections","Proxy chain"), QCoreApplication::translate("Connections","Upload / Download"), QCoreApplication::translate("Connections","Rate ↑ / ↓"), QCoreApplication::translate("Connections","Status"), QCoreApplication::translate("Connections","Process"), QCoreApplication::translate("Connections","Source"), QCoreApplication::translate("Connections","Destination IP"), QCoreApplication::translate("Connections","Started"), QCoreApplication::translate("Connections","Uploaded"), QCoreApplication::translate("Connections","Downloaded"), QCoreApplication::translate("Connections","Upload rate"), QCoreApplication::translate("Connections","Download rate")} : QStringList{QCoreApplication::translate("Connections","Rule type"), QCoreApplication::translate("Connections","Match"), QCoreApplication::translate("Connections","Target policy")}).value(section);
    return {};
}
QVariant ActivityTableModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= rows_.size()) return {};
    const auto row = rows_[index.row()].toObject();
    if (role == Qt::UserRole && connections_) return row.value("id").toString();
    if (role == Qt::UserRole+3 && connections_) return QVariant::fromValue(row);
    if (!connections_) {
        if (role != Qt::DisplayRole && role != Qt::ToolTipRole) return {};
        return row.value(QStringList{"type", "payload", "proxy"}.value(index.column())).toString();
    }
    // Qt asks for decoration/background roles during painting; these never need cell formatting.
    if (role != Qt::DisplayRole && role != Qt::ToolTipRole && role != Qt::UserRole+1 && role != Qt::UserRole+2) return {};
    if (role == Qt::UserRole+1) {
        switch (index.column()) {
        case ConnectionColumns::Bytes: case ConnectionColumns::Download: return row.value("download").toDouble();
        case ConnectionColumns::Upload: return row.value("upload").toDouble();
        case ConnectionColumns::Rates: case ConnectionColumns::DownloadRate: return row.value("_download_rate").toDouble(-1);
        case ConnectionColumns::UploadRate: return row.value("_upload_rate").toDouble(-1);
        case ConnectionColumns::Started: {
            const auto time = QDateTime::fromString(row.value("start").toString(),Qt::ISODateWithMs);
            return time.isValid()?time.toMSecsSinceEpoch():qint64(-1);
        }
        default: break;
        }
    }
    const auto metadata = row.value("metadata").toObject();
    const auto ip = metadata.value("destinationIP").toString();
    const auto rate=[&row](const QString& key) { return row.value(key).isDouble()?formatBytes(row.value(key).toDouble())+"/s":QString("—"); };
    // Display and textual sorting format only the requested column; search/tooltips retain all fields.
    const auto cell = [&](int column) -> QString {
        switch (column) {
        case 0: { const auto host=metadata.value("host").toString(); return endpoint(host.isEmpty()?ip:host,metadata.value("destinationPort").toVariant().toString()); }
        case 1: return metadata.value("network").toString().toUpper();
        case 2: { const auto rule=row.value("rule").toString(), payload=row.value("rulePayload").toString(); return rule.isEmpty()?QString("—"):rule+(payload.isEmpty()?QString():" · "+payload); }
        case 3: { QStringList chain; for (const auto& value:row.value("chains").toArray()) chain.append(value.toString()); return chain.join(" › "); }
        case 4: return formatBytes(row.value("upload").toDouble())+" / "+formatBytes(row.value("download").toDouble());
        case 5: return rate("_upload_rate")+" / "+rate("_download_rate");
        case 6: return !row.value("_active").toBool(true)?QCoreApplication::translate("Connections","Ended snapshot"):row.value("_paused").toBool()?QCoreApplication::translate("Connections","Paused snapshot"):QCoreApplication::translate("Connections","Active");
        case 7: return processName(metadata);
        case 8: return endpoint(metadata.value("sourceIP").toString(),metadata.value("sourcePort").toVariant().toString());
        case 9: return ip.isEmpty()?QString("—"):ip;
        case 10: { const auto time=QDateTime::fromString(row.value("start").toString(),Qt::ISODateWithMs); return time.isValid()?time.toLocalTime().toString("MM-dd HH:mm:ss"):QString("—"); }
        case 11: return formatBytes(row.value("upload").toDouble());
        case 12: return formatBytes(row.value("download").toDouble());
        case 13: return rate("_upload_rate");
        case 14: return rate("_download_rate");
        default: return {};
        }
    };
    if (role == Qt::DisplayRole || role == Qt::UserRole+1) return cell(index.column());
    QStringList cells;
    for (int column=0;column<ConnectionColumns::Count;++column) cells.append(cell(column));
    if (role==Qt::UserRole+2) return (cells.join(' ')+' '+metadata.value("processPath").toString()+' '+metadata.value("process").toString()+' '+metadata.value("sourceIP").toString()+' '+ip).left(4096);
    if (role == Qt::ToolTipRole) {
        const auto known=[](const QString& value) { return value.isEmpty()?QString("—"):value; };
        return QStringList{QCoreApplication::translate("Connections","Target: ")+cells[0],QCoreApplication::translate("Connections","Network: ")+cells[1]+" / "+known(metadata.value("type").toString()),QCoreApplication::translate("Connections","Source: ")+cells[8],QCoreApplication::translate("Connections","Destination IP: ")+known(ip),QCoreApplication::translate("Connections","Matched rule: ")+cells[2],QCoreApplication::translate("Connections","Proxy chain: ")+known(cells[3]),QCoreApplication::translate("Connections","Upload / Download: ")+cells[4],QCoreApplication::translate("Connections","Rate ↑ / ↓: ")+cells[5],QCoreApplication::translate("Connections","Status: ")+cells[6],QCoreApplication::translate("Connections","Process: ")+known(metadata.value("processPath").toString(metadata.value("process").toString())),QCoreApplication::translate("Connections","Started: ")+known(row.value("start").toString()),QCoreApplication::translate("Connections","Left snapshot: ")+known(row.value("_left_at").toString()),QCoreApplication::translate("Connections","Sampled: ")+known(row.value("_observed_at").toString())}.join('\n');
    }
    return {};
}
}
