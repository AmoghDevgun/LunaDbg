#pragma once

#include <QMainWindow>

class TraceTableModel;
class QTableView; 
class QPlainTextEdit;
class QLineEdit;
class QTabWidget;
class DiffWindow;
class RecorderPanel;
class DisasmPanel;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void openTrace();
    void loadTrace(const QString &path);
    void openToken();
    void loadToken(const QString &path);
    void showRow(int row);
    void step(int num);
    void gotoRow(int row);
    void findNext();
    bool rowMatches(int row, const QString &text) const;

    TraceTableModel *m_model;
    QTableView *m_table;
    QPlainTextEdit *m_details;
    QPlainTextEdit *m_token;
    QLineEdit *m_filter;
    QTabWidget *m_tabs;
    DiffWindow *m_diff;
    RecorderPanel *m_recorderPanel;
    DisasmPanel *m_disasm;
};
