#include "Disassembly.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>

static QVector<DisasmRow> loadTextListing(const QByteArray &data) {
    QVector<DisasmRow> rows;
    const QRegularExpression pattern(
        QStringLiteral("^\\s*0x([0-9a-fA-F]+)\\.([0-7])\\s+op(\\d+)\\s+\\((.*?)\\)\\s*(.*)$"));

    const QList<QByteArray> lines = data.split('\n');
    for (const QByteArray &line : lines) {
        const QString text = QString::fromUtf8(line);
        const QRegularExpressionMatch match = pattern.match(text);
        if (!match.hasMatch())
            continue;

        DisasmRow row;
        row.address = QStringLiteral("0x%1.%2").arg(match.captured(1), match.captured(2));
        row.pc = quint64(match.captured(1).toULongLong(nullptr, 16) * 8
                         + match.captured(2).toInt());
        row.op = match.captured(3);
        row.args = match.captured(4).trimmed();
        row.handler = match.captured(5).trimmed();
        rows.append(row);
    }

    return rows;
}

static QVector<DisasmRow> loadJsonListing(const QByteArray &data) {
    QVector<DisasmRow> rows;
    const QJsonDocument document = QJsonDocument::fromJson(data);
    if (!document.isObject())
        return rows;

    const QJsonObject root = document.object();
    QJsonArray sequence = root.value(QStringLiteral("sequence")).toArray();
    if (sequence.isEmpty())
        sequence = root.value(QStringLiteral("trace")).toArray();

    for (const QJsonValue &value : sequence) {
        const QJsonObject object = value.toObject();

        DisasmRow row;
        row.pc = quint64(object.value(QStringLiteral("pc")).toInt());
        row.op = QString::number(object.value(QStringLiteral("op")).toInt());

        QStringList args;
        QJsonArray argArray = object.value(QStringLiteral("ops")).toArray();
        if (argArray.isEmpty())
            argArray = object.value(QStringLiteral("args")).toArray();
        for (const QJsonValue &arg : argArray) {
            if (arg.isString())
                args.append(arg.toString());
            else
                args.append(QString::number(arg.toInt()));
        }
        row.args = args.join(QStringLiteral(", "));
        row.handler = object.value(QStringLiteral("src")).toString();

        row.address = QStringLiteral("0x%1.%2")
                          .arg(QString::number(row.pc / 8, 16), QString::number(row.pc % 8));
        rows.append(row);
    }

    return rows;
}

QVector<DisasmRow> loadAsmListing(const QString &path, QString *error) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = QStringLiteral("cannot open %1").arg(path);
        return {};
    }

    const QByteArray data = file.readAll();
    if (path.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive))
        return loadJsonListing(data);
    return loadTextListing(data);
}
