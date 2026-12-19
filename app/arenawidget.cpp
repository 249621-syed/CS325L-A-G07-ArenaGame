#include "arenawidget.h"
#include <QKeyEvent>
#include <QPainter>
#include <cstring>

static const QColor kColors[] = { "#e6194b", "#3cb44b", "#4363d8", "#f58231", "#911eb4", "#42d4f4",
                                  "#f032e6", "#bfef45", "#fabed4", "#469990", "#dcbeff", "#9a6324" };

ArenaWidget::ArenaWidget(QWidget *parent) : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    memset(&snap_, 0, sizeof snap_);
}

void ArenaWidget::setSnapshot(const Snapshot &s, int myId) { snap_ = s; have_ = true; me_ = myId; update(); }
void ArenaWidget::clearArena() { have_ = false; update(); }

void ArenaWidget::keyPressEvent(QKeyEvent *e)
{
    switch (e->key()) {
    case Qt::Key_Up:    emit command(CMD_UP); break;
    case Qt::Key_Down:  emit command(CMD_DOWN); break;
    case Qt::Key_Left:  emit command(CMD_LEFT); break;
    case Qt::Key_Right: emit command(CMD_RIGHT); break;
    case Qt::Key_Space: emit command(CMD_SHOOT); break;
    default: QWidget::keyPressEvent(e);
    }
}

void ArenaWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), QColor("#1b1f1b"));
    if (!have_) { p.setPen(Qt::gray); p.drawText(rect(), Qt::AlignCenter, "no room"); return; }

    int x0 = 0, y0 = 0, w = ARENA_W, h = ARENA_H;
    if (tile_ && me_ >= 0) {                      /* camera: 9x7 tiles around the player */
        for (int i = 0; i < MAX_PLAYERS; i++)
            if (snap_.p[i].id == me_) { x0 = snap_.p[i].x - 4; y0 = snap_.p[i].y - 3; }
        w = 9; h = 7;
    }
    double cs = qMin(width() / double(w), height() / double(h));
    double ox = (width() - cs * w) / 2, oy = (height() - cs * h) / 2;
    auto cell = [&](int x, int y) { return QRectF(ox + (x - x0) * cs, oy + (y - y0) * cs, cs, cs); };
    auto inside = [&](int x, int y) { return x >= x0 && x < x0 + w && y >= y0 && y < y0 + h; };

    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++) {
            if (x < 0 || y < 0 || x >= ARENA_W || y >= ARENA_H) { p.fillRect(cell(x, y), QColor("#101010")); continue; }
            uint32_t c = tile_ ? tile_(x, y) : (((x + y) & 1) ? 0x2c3a2c : 0x324232);
            p.fillRect(cell(x, y), QColor((c >> 16) & 255, (c >> 8) & 255, c & 255));
        }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ffd700"));
    for (int i = 0; i < MAX_POWER; i++)
        if (snap_.px[i] >= 0 && inside(snap_.px[i], snap_.py[i]))
            p.drawRect(cell(snap_.px[i], snap_.py[i]).adjusted(cs * .25, cs * .25, -cs * .25, -cs * .25));
    p.setBrush(Qt::white);
    for (int i = 0; i < MAX_BULLETS; i++)
        if (snap_.b[i].owner >= 0 && inside(snap_.b[i].x, snap_.b[i].y))
            p.drawEllipse(cell(snap_.b[i].x, snap_.b[i].y).adjusted(cs * .35, cs * .35, -cs * .35, -cs * .35));
    for (int i = 0; i < MAX_PLAYERS; i++) {
        const PlayerState &pl = snap_.p[i];
        if (pl.id < 0 || !inside(pl.x, pl.y)) continue;
        QRectF r = cell(pl.x, pl.y).adjusted(cs * .1, cs * .1, -cs * .1, -cs * .1);
        p.setBrush(kColors[pl.id % 12]);
        p.setPen(pl.id == me_ ? QPen(Qt::white, 2) : Qt::NoPen);
        p.drawEllipse(r);
        p.setPen(Qt::black);
        p.drawText(r, Qt::AlignCenter, QString::number(pl.id));
    }
    if (snap_.state == ROOM_PAUSED) {
        p.fillRect(rect(), QColor(0, 0, 0, 120));
        p.setPen(Qt::white); p.setFont(QFont("sans", 16, QFont::Bold));
        p.drawText(rect(), Qt::AlignCenter, "PAUSED");
    }
}
