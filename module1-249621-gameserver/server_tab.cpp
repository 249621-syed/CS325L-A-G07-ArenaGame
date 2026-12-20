#include "server_tab.h"
#include "arenawidget.h"
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

static const char *kState[] = { "-", "running", "paused", "over" };

ServerTab::ServerTab(QWidget *parent) : QWidget(parent)
{
    rooms_ = new QSpinBox; rooms_->setRange(1, MAX_ROOMS); rooms_->setValue(3);
    policy_ = new QComboBox; policy_->addItems({ "Round Robin", "Shortest Job First" });
    mode_ = new QComboBox; mode_->addItems({ "Single Player vs AI", "Human Multiplayer" });
    difficulty_ = new QComboBox; difficulty_->addItems({ "Easy", "Normal", "Hard" });
    start_ = new QPushButton("Start"); stop_ = new QPushButton("Stop"); stop_->setEnabled(false);
    info_ = new QLabel("server stopped");

    auto *top = new QHBoxLayout;
    top->addWidget(new QLabel("Rooms:")); top->addWidget(rooms_);
    top->addWidget(new QLabel("Mode:")); top->addWidget(mode_);
    top->addWidget(new QLabel("AI difficulty:")); top->addWidget(difficulty_);
    top->addWidget(new QLabel("Command order:")); top->addWidget(policy_);
    top->addWidget(start_); top->addWidget(stop_); top->addStretch();

    table_ = new QTableWidget(MAX_ROOMS, 6);
    table_->setHorizontalHeaderLabels({ "Room", "State", "Players", "Tick", "Winner", "Room control" });
    table_->verticalHeader()->hide();
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table_->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    table_->setMaximumHeight(260);
    for (int i = 0; i < MAX_ROOMS; i++) {
        for (int c = 0; c < 5; c++) table_->setItem(i, c, new QTableWidgetItem);
        auto *w = new QWidget; auto *l = new QHBoxLayout(w); l->setContentsMargins(2, 0, 2, 0);
        pause_[i] = new QPushButton("Pause"); resume_[i] = new QPushButton("Resume"); end_[i] = new QPushButton("End");
        for (auto *b : { pause_[i], resume_[i], end_[i] }) { l->addWidget(b); b->setEnabled(false); }
        table_->setCellWidget(i, 5, w);
        connect(pause_[i],  &QPushButton::clicked, this, [i] { server_room_pause(i); });
        connect(resume_[i], &QPushButton::clicked, this, [i] { server_room_resume(i); });
        connect(end_[i],    &QPushButton::clicked, this, [i] { server_room_end(i); });
    }
    table_->selectRow(0);
    arena_ = new ArenaWidget;

    auto *lay = new QVBoxLayout(this);
    lay->addLayout(top); lay->addWidget(info_); lay->addWidget(table_); lay->addWidget(arena_, 1);

    connect(mode_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) { difficulty_->setEnabled(i == 0); });
    connect(start_, &QPushButton::clicked, this, &ServerTab::onStart);
    connect(stop_, &QPushButton::clicked, this, &ServerTab::onStop);
    connect(policy_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [](int i) { server_set_policy(i); });
    connect(&timer_, &QTimer::timeout, this, &ServerTab::refresh);
    timer_.start(100);
}

void ServerTab::onStart()
{
    server_set_game_mode(mode_->currentIndex() == 0, difficulty_->currentIndex());
    difficulty_->setEnabled(mode_->currentIndex() == 0);
    if (server_start(rooms_->value(), policy_->currentIndex()) == 0) { start_->setEnabled(false); stop_->setEnabled(true); }
    else info_->setText("could not start the server (see the console)");
}

void ServerTab::onStop() { shutdown(); }

void ServerTab::shutdown()
{
    server_stop();
    start_->setEnabled(true); stop_->setEnabled(false);
    arena_->clearArena();
    refresh();
}

void ServerTab::refresh()
{
    ServerView v;
    server_get_view(&v);
    info_->setText(v.running ? QString("running: %1 ticks/s (target 20), average command wait %2 ms")
                                   .arg(v.tick_rate).arg(v.avg_wait_ms, 0, 'f', 2)
                             : "server stopped");
    for (int i = 0; i < MAX_ROOMS; i++) {
        const RoomInfo &r = v.room[i];
        bool used = v.running && r.state != ROOM_IDLE;
        table_->item(i, 0)->setText(QString::number(i));
        table_->item(i, 1)->setText(used ? kState[r.state] : "-");
        table_->item(i, 2)->setText(used ? QString::number(r.players) : "-");
        table_->item(i, 3)->setText(used ? QString::number(r.tick) : "-");
        table_->item(i, 4)->setText(used && r.winner >= 0 ? QString("player %1").arg(r.winner) : "-");
        pause_[i]->setEnabled(v.running && r.state == ROOM_RUNNING);
        resume_[i]->setEnabled(v.running && r.state == ROOM_PAUSED);
        end_[i]->setEnabled(v.running && (r.state == ROOM_RUNNING || r.state == ROOM_PAUSED));
    }
    int sel = table_->currentRow();
    if (v.running && sel >= 0 && v.room[sel].state != ROOM_IDLE) arena_->setSnapshot(v.snap[sel]);
    else arena_->clearArena();
}
