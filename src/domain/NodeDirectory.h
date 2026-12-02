#pragma once
#include <QMap>
#include <QStringList>
namespace banapig {
struct NodeDirectoryEntry {
    QString type;
    QStringList members;
    bool group = false;
};
struct NodeDirectory {
    QString profileId, version, error;
    QMap<QString,NodeDirectoryEntry> entries;
    bool available = false, complete = false;
};
}
