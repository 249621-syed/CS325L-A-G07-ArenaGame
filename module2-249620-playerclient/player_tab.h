/* Member 2, M7: the Player tab (arena view, health / score / ping HUD, Record button, room banner). */
#ifndef PLAYER_TAB_H
#define PLAYER_TAB_H
#include <QWidget>
#include <QTimer>

class QSpinBox; class QPushButton; class QLabel; class ArenaWidget;

class PlayerTab : public QWidget {
    Q_OBJECT
public:
    explicit PlayerTab(QWidget *parent = nullptr);
    void shutdown();
private slots:
    void onConnect();
    void refresh();
private:
    QSpinBox *id_; QPushButton *connect_, *join_, *record_;
    QLabel *hud_, *banner_, *cache_;
    ArenaWidget *arena_;
    QTimer timer_;
    int lastSeq_ = 0;
    qint64 bannerUntil_ = 0;     /* 0 = banner stays until something replaces it */
    bool connected_ = false;
};
#endif
