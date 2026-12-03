#include "OpcodeTable.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

OpcodeTable::OpcodeTable() = default;

bool OpcodeTable::load(const QString &path, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = QStringLiteral("cannot open %1").arg(path);
        return false;
    }

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        if (error)
            *error = QStringLiteral("invalid opcode table");
        return false;
    }

    QJsonObject root = document.object();
    if (root.contains(QStringLiteral("opcodes")))
        root = root.value(QStringLiteral("opcodes")).toObject();

    m_ops.clear();
    for (auto it = root.begin(); it != root.end(); ++it) {
        const QJsonObject entry = it.value().toObject();

        OpcodeInfo info;
        info.mnemonic = entry.value(QStringLiteral("mnemonic")).toString();
        if (info.mnemonic.isEmpty())
            info.mnemonic = QStringLiteral("op") + it.key();
        info.operands = entry.value(QStringLiteral("operands")).toInt(-1);
        info.handler = entry.value(QStringLiteral("handler")).toString();

        m_ops.insert(it.key(), info);
    }

    return true;
}

QString OpcodeTable::mnemonic(const QString &op) const {
    const auto it = m_ops.constFind(op);
    if (it != m_ops.constEnd())
        return it->mnemonic;
    return QStringLiteral("op") + op;
}

int OpcodeTable::operands(const QString &op) const {
    const auto it = m_ops.constFind(op);
    if (it != m_ops.constEnd())
        return it->operands;
    return -1;
}

QString OpcodeTable::handler(const QString &op) const {
    const auto it = m_ops.constFind(op);
    if (it != m_ops.constEnd())
        return it->handler;
    return {};
}
