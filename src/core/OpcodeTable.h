#pragma once

#include <QHash>
#include <QString>

struct OpcodeInfo {
    QString mnemonic;
    int operands;
    QString handler;
};

class OpcodeTable {
public:
    OpcodeTable();

    bool load(const QString &path, QString *error = nullptr);
    QString mnemonic(const QString &op) const;
    int operands(const QString &op) const;
    QString handler(const QString &op) const;

private:
    QHash<QString, OpcodeInfo> m_ops;
};
