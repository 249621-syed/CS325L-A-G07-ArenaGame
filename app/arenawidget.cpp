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
    case Qt::Key_E: emit command(CMD_WEAPON_NEXT); break;
    case Qt::Key_Q: emit command(CMD_WEAPON_PREV); break;
    default: QWidget::keyPressEvent(e);
    }
}

void ArenaWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(rect(), QColor("#101713"));
    if (!have_) {
        p.setPen(QColor("#cbd5e1"));
        p.setFont(QFont("sans", 13, QFont::DemiBold));
        p.drawText(rect(), Qt::AlignCenter, "NO ACTIVE MATCH\nConnect to the server and join a room.");
        return;
    }

    /* Keep the player's local camera, but provide a live radar for the entire 60x30 arena. */
    int x0 = 0, y0 = 0, w = ARENA_W, h = ARENA_H;
    if (tile_ && me_ >= 0) {
        for (int i = 0; i < MAX_PLAYERS; ++i) {
            if (snap_.p[i].id == me_) {
                x0 = qBound(0, snap_.p[i].x - 4, ARENA_W - 9);
                y0 = qBound(0, snap_.p[i].y - 3, ARENA_H - 7);
                break;
            }
        }
        w = 9; h = 7;
    }

    const double cs = qMin(width() / double(w), height() / double(h));
    const double ox = (width() - cs * w) / 2.0;
    const double oy = (height() - cs * h) / 2.0;
    auto cell = [&](int x, int y) { return QRectF(ox + (x - x0) * cs, oy + (y - y0) * cs, cs, cs); };
    auto inside = [&](int x, int y) { return x >= x0 && x < x0 + w && y >= y0 && y < y0 + h; };

    /* Arena floor with subtle grid lines for easier navigation. */
    for (int y = y0; y < y0 + h; ++y) {
        for (int x = x0; x < x0 + w; ++x) {
            if (x < 0 || y < 0 || x >= ARENA_W || y >= ARENA_H) {
                p.fillRect(cell(x, y), QColor("#090d0b"));
                continue;
            }
            const uint32_t c = tile_ ? tile_(x, y) : (((x + y) & 1) ? 0x2c3a2c : 0x324232);
            p.fillRect(cell(x, y), QColor((c >> 16) & 255, (c >> 8) & 255, c & 255));
            p.setPen(QPen(QColor(255, 255, 255, 13), 1));
            p.drawRect(cell(x, y));
        }
    }

    /* Solid cover blocks; server uses the same fixed coordinates for collision. */
    static const int cover[][4] = {{12,6,3,7},{25,4,4,5},{43,7,3,7},{8,19,4,5},{27,21,5,4},{47,18,4,6},{18,13,3,3},{39,13,3,3}};
    for (const auto &o : cover) for (int yy=o[1]; yy<o[1]+o[3]; ++yy) for (int xx=o[0]; xx<o[0]+o[2]; ++xx) if (inside(xx,yy)) {
        QRectF r=cell(xx,yy).adjusted(cs*.04,cs*.04,-cs*.04,-cs*.04);
        p.setPen(QPen(QColor("#a8b3a5"),1)); p.setBrush(QColor("#59665b")); p.drawRoundedRect(r,cs*.10,cs*.10);
        p.setPen(QPen(QColor(255,255,255,35),1)); p.drawLine(r.topLeft()+QPointF(2,2),r.topRight()+QPointF(-2,2));
    }

    /* Health pickups. */
    for (int i = 0; i < MAX_POWER; ++i) {
        if (snap_.px[i] < 0 || !inside(snap_.px[i], snap_.py[i])) continue;
        QRectF r = cell(snap_.px[i], snap_.py[i]).adjusted(cs*.24, cs*.24, -cs*.24, -cs*.24);
        p.setPen(QPen(QColor("#fff3b0"), qMax(1.0, cs*.045)));
        p.setBrush(QColor("#f5c542"));
        p.drawRoundedRect(r, cs*.12, cs*.12);
        p.setPen(QColor("#533d08"));
        p.setFont(QFont("sans", qMax(7, int(cs*.35)), QFont::Bold));
        p.drawText(r, Qt::AlignCenter, "+");
    }

    /* Bullets are drawn in their travel direction. */
    for (int i = 0; i < MAX_BULLETS; ++i) {
        const BulletState &b = snap_.b[i];
        if (b.owner < 0 || !inside(b.x, b.y)) continue;
        QRectF r = cell(b.x, b.y);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#fff7c2"));
        p.drawEllipse(r.center(), cs*.13, cs*.13);
        p.setPen(QPen(QColor("#ffb703"), qMax(1.0, cs*.08), Qt::SolidLine, Qt::RoundCap));
        p.drawLine(r.center(), r.center() - QPointF(b.dx * cs*.22, b.dy * cs*.22));
    }

    /* Players: colored body, facing marker, health bar and readable ID. */
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        const PlayerState &pl = snap_.p[i];
        if (pl.id < 0 || !inside(pl.x, pl.y)) continue;
        const QRectF tile = cell(pl.x, pl.y);
        const QPointF c = tile.center();
        const double radius = cs * .34;
        const QColor color = kColors[pl.id % 12];
        p.setPen(QPen(pl.id == me_ ? QColor("#ffffff") : QColor("#111827"), pl.id == me_ ? 3 : 1.5));
        p.setBrush(color);
        p.drawEllipse(c, radius, radius);
        if (pl.is_ai) { p.setPen(QPen(QColor("#ffdd57"), qMax(1.0,cs*.05))); p.setBrush(Qt::NoBrush); p.drawEllipse(c,radius*.55,radius*.55); }
        static const QPointF dx[4] = {{0,-1},{0,1},{-1,0},{1,0}};
        QPointF tip = c + QPointF(dx[qBound(0, pl.dir, 3)].x() * radius * 1.45,
                                  dx[qBound(0, pl.dir, 3)].y() * radius * 1.45);
        p.setPen(QPen(QColor("#ffffff"), qMax(2.0, cs*.07), Qt::SolidLine, Qt::RoundCap));
        p.drawLine(c, tip);
        p.setPen(Qt::NoPen);
        QRectF bar(tile.left()+cs*.12, tile.top()+cs*.04, cs*.76, cs*.09);
        p.setBrush(QColor("#202020")); p.drawRoundedRect(bar, 2, 2);
        bar.setWidth(bar.width() * qBound(0, pl.health, 100) / 100.0);
        p.setBrush(pl.health > 50 ? QColor("#70e000") : pl.health > 25 ? QColor("#ffb703") : QColor("#ef233c"));
        p.drawRoundedRect(bar, 2, 2);
        p.setPen(QColor("#ffffff"));
        p.setFont(QFont("sans", qMax(7, int(cs*.25)), QFont::Bold));
        p.drawText(tile.adjusted(0, cs*.12, 0, 0), Qt::AlignCenter, QString::number(pl.id));
    }

    /* Live full-arena radar: this makes distant opponents visible even outside the camera. */
    const qreal radarW = qMin<qreal>(width() * .30, 210.0);
    const qreal radarH = radarW * ARENA_H / qreal(ARENA_W);
    const QRectF radar(width() - radarW - 12, 12, radarW, radarH);
    p.setPen(QPen(QColor("#dbeafe"), 1.5));
    p.setBrush(QColor(8, 15, 13, 225));
    p.drawRoundedRect(radar.adjusted(-5, -5, 5, 5), 7, 7);
    p.setPen(QColor("#a7f3d0"));
    p.setFont(QFont("sans", 8, QFont::Bold));
    p.drawText(QRectF(radar.left(), radar.top()-1, radar.width(), 13), Qt::AlignCenter, "ARENA RADAR");
    p.setPen(QPen(QColor(120, 150, 130, 90), 1));
    p.setBrush(QColor("#24372c"));
    p.drawRect(radar);
    for (int i = 0; i < MAX_PLAYERS; ++i) {
        const PlayerState &pl = snap_.p[i];
        if (pl.id < 0) continue;
        const QPointF dot(radar.left() + (pl.x + .5) * radar.width() / ARENA_W,
                          radar.top() + (pl.y + .5) * radar.height() / ARENA_H);
        p.setPen(QPen(pl.id == me_ ? Qt::white : QColor("#07110b"), pl.id == me_ ? 2 : 1));
        p.setBrush(kColors[pl.id % 12]);
        p.drawEllipse(dot, pl.id == me_ ? 5 : 4, pl.id == me_ ? 5 : 4);
    }
    /* Show the local camera rectangle on the radar. */
    if (w != ARENA_W || h != ARENA_H) {
        QRectF view(radar.left() + x0 * radar.width()/ARENA_W,
                    radar.top() + y0 * radar.height()/ARENA_H,
                    w * radar.width()/ARENA_W, h * radar.height()/ARENA_H);
        p.setBrush(Qt::NoBrush); p.setPen(QPen(QColor("#ffffff"), 1, Qt::DashLine)); p.drawRect(view);
    }

    if (snap_.state == ROOM_PAUSED) {
        p.fillRect(rect(), QColor(0, 0, 0, 150));
        p.setPen(Qt::white); p.setFont(QFont("sans", 18, QFont::Bold));
        p.drawText(rect(), Qt::AlignCenter, "MATCH PAUSED");
    } else if (snap_.state == ROOM_OVER) {
        p.fillRect(rect(), QColor(0, 0, 0, 150));
        p.setPen(Qt::white); p.setFont(QFont("sans", 18, QFont::Bold));
        QString result = "MATCH OVER";
        for (int i=0;i<MAX_PLAYERS;++i) if (snap_.p[i].id>=0 && snap_.p[i].score>=WIN_SCORE) result=QString("PLAYER %1 WINS!").arg(snap_.p[i].id);
        p.drawText(rect(), Qt::AlignCenter, result);
    }
}
