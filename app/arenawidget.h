/* Draws one room: used by the Server tab (whole arena) and the Player tab (camera around the player). */
#ifndef ARENAWIDGET_H
#define ARENAWIDGET_H
#include <QWidget>
#include "protocol.h"

class ArenaWidget : public QWidget {
    Q_OBJECT
public:
    explicit ArenaWidget(QWidget *parent = nullptr);
    void setSnapshot(const Snapshot &s, int myId = -1);
    void clearArena();
    /* camera mode: only the 9x7 tiles around the player, tile colors come from tileColor (the tile cache) */
    void setCamera(uint32_t (*tileColor)(int, int)) { tile_ = tileColor; }
signals:
    void command(int cmd);
protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *e) override;
    QSize minimumSizeHint() const override { return QSize(270, 210); }
private:
    Snapshot snap_;
    bool have_ = false;
    int me_ = -1;
    uint32_t (*tile_)(int, int) = nullptr;
};
#endif
