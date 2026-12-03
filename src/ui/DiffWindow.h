#pragma once

#include "core/TraceRow.h"

#include <QVector>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QTableView;
class TraceTableModel;

class DiffWindow : public QWidget {
    Q_OBJECT

public:
    explicit DiffWindow(QWidget *parent = nullptr);

    void loadLeft(const QString &path);
    void loadRight(const QString &path);
    void compare();

private:
    void openLeft();
    void openRight();
    void jumpToDivergence();
    void showRow(int row);
    QString formatRow(const QVector<TraceRow> &rows, int row) const;

    TraceTableModel *m_leftModel;
    TraceTableModel *m_rightModel;
    QTableView *m_leftTable;
    QTableView *m_rightTable;
    QPlainTextEdit *m_details;
    QLabel *m_leftLabel;
    QLabel *m_rightLabel;
    QLabel *m_status;
    QVector<TraceRow> m_leftRows;
    QVector<TraceRow> m_rightRows;
    int m_divergence;
};
