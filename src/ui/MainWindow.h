#pragma once

#include <QMainWindow>

class TraceTableModel;
class QTableView; 
class QPlainTextEdit;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void openTrace();
    void loadTrace(const QString &path);
    void showRow(int row);
    void step(int num);
    void gotoRow(int row);

    TraceTableModel *m_model;
    QTableView *m_table;
    QPlainTextEdit *m_details;
};
