#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include <QMainWindow>
#include <QTimer>
class ServerTab; class PlayerTab;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
protected:
    void closeEvent(QCloseEvent *e) override;
private:
    void shutdownAll();
    ServerTab *server_; PlayerTab *player_;
    QTimer sigTimer_;
};
#endif
