#pragma once
// CONTRACT owner=ui layer=ui
// invariant: row identity, current selection, observed runtime and update activity are independent roles
// forbidden: publishing source tokens or inferring runtime and update identity from selection
// lifecycle: UI-thread snapshots; incremental signals follow stable object IDs
// tests: ui_components, workspace_profiles_ui
// spec: docs/architecture.md
#include <QCoreApplication>
#include "domain/Types.h"
#include "common/Translation.h"
#include "RelativeTime.h"
#include "profile/SubscriptionInfo.h"
#include "domain/WireGuardProfile.h"
#include <QAbstractListModel>
#include <QHash>
#include <QSet>
#include <QDateTime>
#include <QFileInfo>
#include <QUrl>

namespace banapig {
// A single ordered snapshot for both URL and file profiles. UI actions use
// ProfileId, never the row number, because an update can rebuild the model.
class ProfileRowModel final : public QAbstractListModel {
public:
    // data() 的自定义角色；列固定为 1。
    enum Role { RowRole = Qt::UserRole + 1, IsCurrent, Kind, ProfileId, Detail, UsageRatio, UsageText,
                SourceLabel, UpdatedLabel, CanRefresh, HasCandidate, UpdateError, MixedEngines, IsRunning, ActiveVersion, CandidateVersion, UpdatedAt, Updating };
    explicit ProfileRowModel(QObject* parent = nullptr) : QAbstractListModel(parent) {
        connect(&Translation::instance(),&Translation::languageChanged,this,[this]{
            if(rowCount()>0)emit dataChanged(index(0),index(rowCount()-1));
        });
    }
    void setProfiles(QVector<Profile> profiles,QVector<WireGuardProfile> tunnels={}) {
        beginResetModel(); profiles_=std::move(profiles); tunnels_=std::move(tunnels); endResetModel();
    }
    // 增量刷新：行身份是稳定 id，只对真正变动的行发 dataChanged，新增/删除走
    // beginInsertRows/beginRemoveRows；只有行顺序发生改变时才退回整表重置。
    // 卡片控件因此不会在普通刷新里被销毁重建，选中/焦点/滚动位置天然保留。
    void applySnapshot(QVector<Profile> profiles,QVector<WireGuardProfile> tunnels={}) {
        const QVector<Profile> previousProfiles=profiles_;
        const QVector<WireGuardProfile> previousTunnels=tunnels_;
        QStringList current,next;
        for (const auto& profile:profiles_) current.append(profile.id);
        for (const auto& tunnel:tunnels_) current.append(tunnel.id);
        for (const auto& profile:profiles) next.append(profile.id);
        for (const auto& tunnel:tunnels) next.append(tunnel.id);
        const QSet<QString> incoming(next.cbegin(),next.cend()),existing(current.cbegin(),current.cend());
        QStringList survivors,kept;
        for (const auto& id:current) if (incoming.contains(id)) survivors.append(id);
        for (const auto& id:next) if (existing.contains(id)) kept.append(id);
        // 行顺序变化不做增量（会产生移动信号）；退回重置是安全且少见的分支。
        if (survivors!=kept) { setProfiles(std::move(profiles),std::move(tunnels)); return; }
        QHash<QString,Profile> profileById; for (const auto& profile:profiles) profileById.insert(profile.id,profile);
        QHash<QString,WireGuardProfile> tunnelById; for (const auto& tunnel:tunnels) tunnelById.insert(tunnel.id,tunnel);
        // 删除：从后往前，相邻的合成一段。
        for (int row=current.size()-1;row>=0;) {
            if (incoming.contains(current.at(row))) { --row; continue; }
            int first=row; while (first>0&&!incoming.contains(current.at(first-1))) --first;
            beginRemoveRows({},first,row);
            for (int index=row;index>=first;--index) {
                if (index<profiles_.size()) profiles_.removeAt(index); else tunnels_.removeAt(index-profiles_.size());
            }
            endRemoveRows();
            row=first-1;
        }
        // 插入：按目标顺序把连续新增的一段插到它该在的位置。
        int row=0;
        for (int index=0;index<next.size();++index) {
            if (row<profiles_.size()+tunnels_.size()&&rowIdAt(row)==next.at(index)) { ++row; continue; }
            int run=1; while (index+run<next.size()&&!existing.contains(next.at(index+run))) ++run;
            beginInsertRows({},row,row+run-1);
            for (int offset=0;offset<run;++offset) {
                const auto& id=next.at(index+offset);
                if (profileById.contains(id)) profiles_.insert(qMin(row,profiles_.size()),profileById.value(id));
                else tunnels_.insert(qMax(0,row-profiles_.size()),tunnelById.value(id));
                ++row;
            }
            endInsertRows();
            index+=run-1;
        }
        // 变更：按 id 比较新旧条目，只对真正变化的行发 dataChanged（相邻的合成一段）。
        // 结构同步阶段只负责增删与顺序，这里一次性换上完整新快照。
        QHash<QString,int> previousProfileIndex;
        for (int index=0;index<previousProfiles.size();++index) previousProfileIndex.insert(previousProfiles[index].id,index);
        QHash<QString,WireGuardProfile> previousTunnelsById;
        for (const auto& tunnel:previousTunnels) previousTunnelsById.insert(tunnel.id,tunnel);
        const bool mixedChanged=previousTunnels.isEmpty()!=tunnels.isEmpty();
        profiles_=std::move(profiles); tunnels_=std::move(tunnels);
        int runStart=-1;
        for (int position=0;position<=profiles_.size()+tunnels_.size();++position) {
            bool differs=false;
            if (position<profiles_.size()+tunnels_.size()) {
                const auto id=rowIdAt(position);
                const bool profile=position<profiles_.size();
                const auto tunnelIndex=position-profiles_.size();
                if (profile) differs=previousProfileIndex.contains(id)
                    &&previousProfiles.at(previousProfileIndex.value(id)).toJson()!=profiles_.at(position).toJson();
                else differs=previousTunnelsById.contains(id)&&!sameTunnel(previousTunnelsById.value(id),tunnels_.at(tunnelIndex));
                if (mixedChanged) differs=true;
            }
            if (differs&&runStart<0) runStart=position;
            if (!differs&&runStart>=0) { emit dataChanged(index(runStart),index(position-1)); runStart=-1; }
        }
    }
    void setWireGuardSelection(const QString& id) {
        if(wireGuardSelectedId_==id)return;wireGuardSelectedId_=id;
        if(!tunnels_.isEmpty())emit dataChanged(index(profiles_.size()),index(rowCount()-1));
    }
    void setWireGuardState(const QString& id) {
        if (wireGuardId_==id) return;
        wireGuardId_=id;
        if (!tunnels_.isEmpty()) emit dataChanged(index(profiles_.size()),index(rowCount()-1));
    }
    void setState(const QString& activeId, bool ready) {
        if (activeId_ == activeId && ready_ == ready) return;
        activeId_ = activeId; ready_ = ready;
        if (!profiles_.isEmpty()) emit dataChanged(index(0), index(profiles_.size() - 1));
    }
    void setUpdatingProfile(const QString& id) {
        if(updatingId_==id)return;const auto previous=updatingId_;updatingId_=id;
        for(int row=0;row<profiles_.size();++row)if(profiles_[row].id==previous||profiles_[row].id==id)emit dataChanged(index(row),index(row));
    }
    const Profile* profile(int row) const { return row >= 0 && row < profiles_.size() ? &profiles_[row] : nullptr; }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : profiles_.size()+tunnels_.size(); }
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
        const auto* profile = this->profile(index.row());
        if (!profile) {
            const auto row=index.row()-profiles_.size();
            if (row<0||row>=tunnels_.size()) return {};
            const auto& tunnel=tunnels_[row];
            switch (role) {
            case ActiveVersion: return tunnel.active;
            case CandidateVersion: return tunnel.candidate;
            case Qt::DisplayRole: return tunnel.name;
            case ProfileId: return tunnel.id;
            case Kind: return QString("wireguard");
            case IsCurrent: return tunnel.id==wireGuardSelectedId_;
            case IsRunning: return tunnel.id==wireGuardId_;
            case SourceLabel: return QString(QCoreApplication::translate("ProfileRowModel","WireGuard tunnel"));
            case UpdatedAt: return tunnel.updated;
            case UpdatedLabel: return relativeUpdateTime(tunnel.updated);
            case HasCandidate: return !tunnel.active.isEmpty() && tunnel.candidate!=tunnel.active;
            case Detail:
            case Qt::ToolTipRole: return QString(QCoreApplication::translate("ProfileRowModel","%1 \u00b7 WireGuard tunnel \u00b7 %2 peers")).arg(tunnel.name).arg(tunnel.summary.value("peer_count").toInt());
            default: return {};
            }
        }
        const bool active = !activeId_.isEmpty() && profile->id == activeId_;
        const bool pending = !profile->active.isEmpty() && !profile->candidate.isEmpty() && profile->candidate != profile->active;
        const auto stamp = QDateTime::fromString(profile->updated, Qt::ISODate).toLocalTime();
        const auto when = stamp.isValid() ? stamp.toString("MM-dd HH:mm") : QCoreApplication::translate("ProfileRowModel","Not fetched yet");
        switch (role) {
        case ActiveVersion: return profile->active;
        case CandidateVersion: return profile->candidate;
        case Qt::DisplayRole: return profile->name;
        case ProfileId: return profile->id;
        case Kind: return profile->sourceType == QStringLiteral("url") ? QStringLiteral("remote") : QStringLiteral("local");
        case MixedEngines: return !tunnels_.isEmpty();
        case IsCurrent: return active;
        case IsRunning: return active&&ready_;
        case Updating: return profile->id==updatingId_;
        case SourceLabel: {
            if (profile->sourceType != "url")
                return (tunnels_.isEmpty()?QString():QString(QCoreApplication::translate("ProfileRowModel","Proxy \u00b7 ")))+
                    (profile->source.isEmpty() ? QCoreApplication::translate("ProfileRowModel","Local snapshot") : QFileInfo(profile->source).fileName());
            const QUrl source(profile->source);
            if (source.host().isEmpty()) return QCoreApplication::translate("ProfileRowModel","Remote subscription");
            QUrl publicUrl;
            publicUrl.setScheme(source.scheme());
            publicUrl.setHost(source.host());
            publicUrl.setPort(source.port());
            return (tunnels_.isEmpty()?QString():QString(QCoreApplication::translate("ProfileRowModel","Proxy \u00b7 ")))+publicUrl.toDisplayString();
        }
        case UpdatedAt: return profile->updated;
        case UpdatedLabel: return relativeUpdateTime(profile->updated);
        case CanRefresh: return !profile->source.isEmpty();
        case HasCandidate: return pending;
        case UpdateError: return profile->updateError;
        case Detail: {
            QString detail = profile->sourceType == "url"
                ? QString(QCoreApplication::translate("ProfileRowModel","Remote subscription \u00b7 %1 \u00b7 check every %2 hours")).arg(when).arg(profile->updateIntervalHours)
                : QString(QCoreApplication::translate("ProfileRowModel","Local profile \u00b7 %1")).arg(when);
            if (active) detail += ready_ ? QCoreApplication::translate("ProfileRowModel"," \u00b7 Running") : QCoreApplication::translate("ProfileRowModel"," \u00b7 Selected \u00b7 Stopped");
            else detail += QCoreApplication::translate("ProfileRowModel"," \u00b7 Not in use");
            if (pending) detail += QCoreApplication::translate("ProfileRowModel"," \u00b7 Update ready to apply");
            if (!profile->updateError.isEmpty()) detail += QCoreApplication::translate("ProfileRowModel"," \u00b7 Update failed; previous version kept");
            return detail;
        }
        case UsageRatio: {
            const auto& info = profile->subscriptionInfo;
            if (!SubscriptionInfo::valid(info) || !info.contains("total")) return 0.0;
            const auto total = info.value("total").toString().toLongLong();
            if (total <= 0) return 0.0;
            const auto used = info.value("upload").toString().toLongLong() + info.value("download").toString().toLongLong();
            return double(used) / double(total);
        }
        case UsageText: {
            const auto summary = SubscriptionInfo::summary(profile->subscriptionInfo);
            return summary;
        }
        case Qt::ToolTipRole: return profile->name + QCoreApplication::translate("ProfileRowModel","\nClick the card to open its contents\n") + data(index, Detail).toString() + (profile->updateError.isEmpty() ? QString() : "\n" + profile->updateError);
        default: return {};
        }
    }
private:
    // applySnapshot 的行身份与内容比较：只在这些字段变化时才算"该行变了"。
    QString rowIdAt(int row) const {
        if (row<0) return {};
        if (row<profiles_.size()) return profiles_[row].id;
        const auto index=row-profiles_.size();
        return index<tunnels_.size()?tunnels_[index].id:QString();
    }
    static bool sameTunnel(const WireGuardProfile& a,const WireGuardProfile& b) {
        return a.id==b.id&&a.name==b.name&&a.active==b.active&&a.candidate==b.candidate
            &&a.updated==b.updated&&a.summary==b.summary;
    }
    QVector<Profile> profiles_;
    QVector<WireGuardProfile> tunnels_;
    QString wireGuardId_,wireGuardSelectedId_;
    QString activeId_,updatingId_;
    bool ready_ = false;
};
}
