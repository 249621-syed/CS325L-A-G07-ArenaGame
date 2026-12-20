#include "player_tab.h"
#include "arenawidget.h"
#include "client.h"
#include <QDateTime>
#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

PlayerTab::PlayerTab(QWidget *parent) : QWidget(parent)
{
    id_ = new QSpinBox; id_->setRange(0, MAX_HUMAN_PLAYERS - 1); id_->setValue(0);
    connect_ = new QPushButton("Connect"); join_ = new QPushButton("Join room"); join_->setEnabled(false);
    record_ = new QPushButton("Record"); record_->setCheckable(true); record_->setEnabled(false);
    hud_ = new QLabel("not connected"); hud_->setStyleSheet("font-weight:bold; font-size:14px;");
    cache_ = new QLabel;
    banner_ = new QLabel; banner_->setAlignment(Qt::AlignCenter); banner_->setMinimumHeight(28);
    arena_ = new ArenaWidget; arena_->setCamera(client_tile_color);

    auto *top = new QHBoxLayout;
    top->addWidget(new QLabel("Player id:")); top->addWidget(id_);
    top->addWidget(connect_); top->addWidget(join_); top->addWidget(record_); top->addStretch();
    auto *lay = new QVBoxLayout(this);
    lay->addLayout(top); lay->addWidget(hud_); lay->addWidget(banner_); lay->addWidget(arena_, 1);
    lay->addWidget(cache_);
    auto *help = new QLabel("HOW TO PLAY  |  Click the arena to focus  |  Arrow keys: move/aim  |  Space: fire  |  Q/E: change weapon  |  First to 5 kills wins  |  Gold +: health pickup  |  Radar: players");
    help->setWordWrap(true);
    help->setStyleSheet("color:#d7e5dc; background:#17251d; padding:7px; border-radius:5px; font-weight:600;");
    lay->addWidget(help);

    connect(connect_, &QPushButton::clicked, this, &PlayerTab::onConnect);
    connect(join_, &QPushButton::clicked, this, [] { client_join(); });
    connect(record_, &QPushButton::clicked, this, [] { client_toggle_recording(); });   /* raises SIGUSR1 */
    connect(arena_, &ArenaWidget::command, this, [](int c) { client_send(c); });
    connect(&timer_, &QTimer::timeout, this, &PlayerTab::refresh);
    timer_.start(50);
}

void PlayerTab::onConnect()
{
    if (connected_) { shutdown(); return; }
    if (client_start(id_->value()) == 0) {
        connected_ = true; lastSeq_ = 0;
        connect_->setText("Disconnect"); join_->setEnabled(true); record_->setEnabled(true); id_->setEnabled(false);
        banner_->setText(""); banner_->setStyleSheet("");
        arena_->setFocus();
    } else {
        banner_->setText("Server is not running. Start it in the Server tab first.");
        banner_->setStyleSheet("background:#8a2b2b; color:white;");
    }
}

void PlayerTab::shutdown()
{
    client_stop();
    connected_ = false;
    connect_->setText("Connect"); join_->setEnabled(false); record_->setEnabled(false); record_->setChecked(false);
    id_->setEnabled(true);
    hud_->setText("not connected"); arena_->clearArena();
}

void PlayerTab::refresh()
{
    if (!connected_) return;
    ClientView v;
    client_get_view(&v);
    if (v.server_lost) {
        shutdown();
        banner_->setText("Server lost");
        banner_->setStyleSheet("background:#8a2b2b; color:white; font-weight:bold;");
        return;
    }
    record_->setChecked(v.recording);
    record_->setText(v.recording ? "Recording..." : "Record");

    int hp = 0, sc = 0;
    if (v.have_snap && v.in_room) {
        int playersInRoom = 0;
        for (int i = 0; i < MAX_PLAYERS; i++) {
            if (v.snap.p[i].id >= 0) ++playersInRoom;
            if (v.snap.p[i].id == v.my_id) { hp = v.snap.p[i].health; sc = v.snap.p[i].score; }
        }
        QString weapon="Pistol"; for(int i=0;i<MAX_PLAYERS;i++) if(v.snap.p[i].id==v.my_id) weapon=v.snap.p[i].weapon==1?"Rapid":v.snap.p[i].weapon==2?"Heavy":"Pistol";
        hud_->setText(QString("HP %1/100   KILLS %2/%3   PLAYERS %4   %5   TIME %6:%7   PING %8 ms   ROOM %9")
                          .arg(hp).arg(sc).arg(WIN_SCORE).arg(playersInRoom).arg(weapon).arg(v.snap.tick/1200,2,10,QChar('0')).arg((v.snap.tick/20)%60,2,10,QChar('0')).arg(v.ping_ms).arg(v.snap.room));
        hud_->setStyleSheet("font-weight:800; font-size:14px; color:#e7f5ec; background:#17251d; padding:7px; border-radius:5px;");
        arena_->setSnapshot(v.snap, v.my_id);
    } else {
        hud_->setText(v.connected ? "In the lobby - waiting for a room" : "Connected - waiting for the server");
        arena_->clearArena();
    }
    cache_->setText(QString("Tile cache: %1 hits, %2 misses").arg(v.cache_hits).arg(v.cache_misses));

    if (v.event_seq != lastSeq_) {                       /* a room event arrived: show the banner */
        lastSeq_ = v.event_seq;
        QString t, css = "background:#b8860b; color:white; font-weight:bold;";
        bannerUntil_ = 0;
        switch (v.last_event.type) {
        case EV_PAUSED:  t = "Room paused by the host"; break;
        case EV_RESUMED: t = "Room resumed"; bannerUntil_ = QDateTime::currentMSecsSinceEpoch() + 2000; css = "background:#2b7a2b; color:white; font-weight:bold;"; break;
        case EV_MATCH_OVER: t = QString("MATCH FINISHED - PLAYER %1 WINS!").arg(v.last_event.winner); QApplication::beep(); break;
        case EV_ENDED:  t = "Room ended by the host. Back to the lobby."; break;
        case EV_CLOSED: t = "Room closed. Back to the lobby."; break;
        }
        banner_->setText(t); banner_->setStyleSheet(css);
    }
    if (bannerUntil_ && QDateTime::currentMSecsSinceEpoch() > bannerUntil_) { banner_->setText(""); banner_->setStyleSheet(""); bannerUntil_ = 0; }
}
