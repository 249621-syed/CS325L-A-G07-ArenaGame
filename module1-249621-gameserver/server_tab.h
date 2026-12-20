/* Member 1, M7: the Server tab (live arena, room table, tick rate, Start / Stop, room buttons). */
#ifndef SERVER_TAB_H
#define SERVER_TAB_H
#include <QWidget>
#include <QTimer>
#include "server.h"

class QSpinBox; class QComboBox; class QPushButton; class QLabel; class QTableWidget; class ArenaWidget;

class ServerTab : public QWidget {
    Q_OBJECT
public:
    explicit ServerTab(QWidget *parent = nullptr);
    void shutdown();                       /* Ctrl+C / window close: stop server, reap children, remove FIFOs */
private slots:
    void onStart();
    void onStop();
    void refresh();
private:
    QSpinBox *rooms_; QComboBox *policy_; QComboBox *mode_; QComboBox *difficulty_; QPushButton *start_, *stop_;
    QLabel *info_; QTableWidget *table_; ArenaWidget *arena_;
    QPushButton *pause_[MAX_ROOMS], *resume_[MAX_ROOMS], *end_[MAX_ROOMS];
    QTimer timer_;
};
#endif
