#pragma once
#include "common/Translation.h"
#include "domain/LocalizedText.h"
#include "NodePresentation.h"
#include "ProxyTableModel.h"
#include <QtWidgets>
#include <utility>

namespace banapig {
// 节点行列表（H3 / 原型 01）：一张列表卡片里两段「手动选择 / 自动策略组」。
// 分组不是独立模型：过滤结果（NodeFilter）提供成员，NodeRowModel 把它们拍平成
// 「组头行 + 成员行」交给 QListView。折叠、计数与选路说明因此只在一处计算。
// 会随语言变化的文本只保存 LocalizedText，绘制时 render()；语言切换只发 dataChanged。
class NodeRowModel final : public QAbstractTableModel {
public:
    // data() 的自定义角色：委托据此区分行类型并取副标题。
    enum Role {
        RowKind = Qt::UserRole + 20,   // 0 组头 / 1 成员
        IsAutoGroup, IsCurrent, RegionCode, LatencyText, Subtitle, GroupNote, GroupCollapsed, SourceName, SourceStamp,
        IsNestedGroup, DelayFailed
    };
    explicit NodeRowModel(QObject* parent = nullptr) : QAbstractTableModel(parent) {
        // 语言切换只刷新呈现：不重置模型，选中与滚动位置保持。
        connect(&Translation::instance(), &Translation::languageChanged, this, &NodeRowModel::refreshPresentation);
    }
    // source 为 NodeFilter（任何以 UserRole 0 列给出成员名的模型都可以）。
    void setSource(QAbstractItemModel* source) {
        source_ = source;
        if (source_) {
            connect(source_, &QAbstractItemModel::modelReset, this, &NodeRowModel::rebuild);
            connect(source_, &QAbstractItemModel::layoutChanged, this, &NodeRowModel::rebuild);
            connect(source_, &QAbstractItemModel::rowsInserted, this, &NodeRowModel::rebuild);
            connect(source_, &QAbstractItemModel::rowsRemoved, this, &NodeRowModel::rebuild);
            connect(source_, &QAbstractItemModel::dataChanged, this, [this] { if (!rows_.isEmpty()) emit dataChanged(index(0, 0), index(rows_.size() - 1, 0)); });
        }
        rebuild();
    }
    // 组类型决定整段归入「手动选择」还是「自动策略组」（Selector 手动，URLTest/Fallback 自动）。
    void setGroupAutomatic(bool automatic) { if (groupAutomatic_ == automatic) return; groupAutomatic_ = automatic; rebuild(); }
    // 组名、当前项与来源名只保存源/字面值；显示文本在 data()（绘制路径）里才 render()。
    void setGroupContext(const QString& name, LocalizedText current) {
        groupName_=LocalizedText::literal(name); groupCurrent_=std::move(current); refreshHeader();
    }
    void setSourceContext(const QString& name,const QString& stamp) {
        sourceName_=LocalizedText::literal(name); sourceStamp_=stamp; refreshHeader();
    }
    // 呈现刷新入口：只对当前行范围重发 dataChanged，不 reset/不重建/不改选中。
    void refreshPresentation() {
        if (!rows_.isEmpty()) emit dataChanged(index(0,0), index(rows_.size()-1,0));
    }
    bool groupAutomatic() const { return groupAutomatic_; }
    void setCollapsed(bool automaticGroup, bool collapsed) {
        auto& value = automaticGroup ? autoCollapsed_ : manualCollapsed_;
        if (value == collapsed) return; value = collapsed; rebuild();
    }
    bool collapsed(bool automaticGroup) const { return automaticGroup ? autoCollapsed_ : manualCollapsed_; }
    void setCurrent(const QString& name) { if (current_ == name) return; current_ = name; if (!rows_.isEmpty()) emit dataChanged(index(0, 0), index(rows_.size() - 1, 0)); }
    QString current() const { return current_; }
    bool rowIsHeader(int row) const { return rows_.value(row).member < 0; }
    bool rowAutomatic(int row) const { return rows_.value(row).group == 1; }
    QString memberAt(int row) const { const auto& value = rows_.value(row); return value.member < 0 ? QString() : members_.value(value.member); }
    int rowOfMember(const QString& name) const { const int member = members_.indexOf(name); if (member < 0) return -1; for (int i = 0; i < rows_.size(); ++i) if (rows_[i].member == member) return i; return -1; }
    QModelIndex indexForRow(int row) const { return index(row, 0); }
    void rebuild() {
        beginResetModel();
        members_.clear();
        if (source_) for (int row = 0; row < source_->rowCount(); ++row) members_.append(source_->data(source_->index(row, 0), Qt::UserRole).toString());
        rows_.clear();
        // 空段不留组头：只有成员非空才写组头。
        const bool automatic = groupAutomatic_;
        if (!members_.isEmpty()) {
            rows_.append({automatic ? 1 : 0, -1});
            if (!collapsed(automatic)) for (int i = 0; i < members_.size(); ++i) rows_.append({automatic ? 1 : 0, i});
        }
        endResetModel();
    }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : rows_.size(); }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 1; }
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override {
        if (!index.isValid() || index.row() >= rows_.size()) return {};
        const auto& row = rows_[index.row()];
        const bool automatic = row.group == 1;
        if (row.member < 0) {
            switch (role) {
            case RowKind: return 0;
            case Qt::DisplayRole: {
                const auto name=groupName_.render();
                return name.isEmpty()?(automatic?localized("Nodes","Automatic group"):localized("Nodes","Manual selection")).render():name;
            }
            case SourceName: return sourceName_.render();
            case SourceStamp: return sourceStamp_;
            case GroupNote: return localized("Nodes","Items: %1").arg(members_.size()).render();
            case GroupCollapsed: return collapsed(automatic);
            case Subtitle: {
                const auto current=groupCurrent_.render();
                return current.isEmpty()?localized("Nodes","No member selected").render()
                                       :localized("Nodes","Current → ").render()+current;
            }
            case IsAutoGroup: return automatic;
            default: return {};
            }
        }
        const auto name = members_.value(row.member);
        // members_ 与 source_ 的行是同序一一对应（rebuild 按行号填充），所以 row.member
        // 就是源行号：这里必须直接用它，按名字线性查找会让渲染退化成 O(n²)。
        const auto column = [this, &row](int value) { return source_->index(row.member, value); };
        switch (role) {
        case RowKind: return 1;
        case IsAutoGroup: return automatic;
        case IsCurrent: return name == current_;
        case IsNestedGroup: return source_->data(column(0),ProxyTableModel::IsGroup);
        case DelayFailed: return source_->data(column(2),ProxyTableModel::DelayFailed);
        case RegionCode: return NodePresentation::location(name).code;
        case LatencyText: return source_->data(column(2), Qt::DisplayRole);
        case Subtitle: {
            const auto type = source_->data(column(1), Qt::DisplayRole).toString();
            return data(index,IsNestedGroup).toBool() ? localized("Nodes","Nested group").render() : type;
        }
        case Qt::AccessibleTextRole: return name+" · "+data(index,Subtitle).toString()+" · "+data(index,LatencyText).toString()+(name==current_?localized("Nodes"," · current member").render():QString());
        case Qt::AccessibleDescriptionRole: return automatic?localized("Nodes","Automatic routing; Enter does not change the member. F5: test; Ctrl+I: details").render():localized("Nodes","Enter: select member; F5: test; Ctrl+I: details").render();
        case Qt::DisplayRole: return name;
        case Qt::ToolTipRole: return source_->data(column(0), Qt::ToolTipRole);
        default: return {};
        }
    }
private:
    struct Row { int group = 0; int member = -1; };
    // 组头字段受影响时只刷新组头行；成员行只在语言切换时由 refreshPresentation() 刷新。
    void refreshHeader() { if (!rows_.isEmpty()) emit dataChanged(index(0,0),index(0,0)); }
    QAbstractItemModel* source_ = nullptr;
    QStringList members_;
    QVector<Row> rows_;
    QString current_,sourceStamp_;
    LocalizedText groupName_,groupCurrent_,sourceName_;
    bool groupAutomatic_ = false, manualCollapsed_ = false, autoCollapsed_ = false;
};
}
