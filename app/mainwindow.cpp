#include "mainwindow.h"
#include "server_tab.h"
#include "player_tab.h"
#include <QApplication>
#include <QCloseEvent>
#include <QTabWidget>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>
#include <csignal>

volatile sig_atomic_t g_sigint = 0;      /* set by the SIGINT handler in main.cpp */

MainWindow::MainWindow()
{
    setWindowTitle("ARENA COMBAT | CS325L Group 07");
    resize(1120, 900);
    setStyleSheet(R"CSS(
      QMainWindow,QWidget { background:#101a18; color:#e7f0eb; font-family:'DejaVu Sans'; }
      QTabWidget::pane { border:1px solid #344b42; top:-1px; }
      QTabBar::tab { background:#1b2b25; color:#c8d8cf; padding:11px 20px; margin-right:3px; border-top-left-radius:7px; border-top-right-radius:7px; }
      QTabBar::tab:selected { background:#2c493b; color:#ffffff; }
      QPushButton { background:#c99b35; color:#172018; border:0; border-radius:7px; padding:10px 18px; font-weight:800; }
      QPushButton:hover { background:#e2b94f; }
      QComboBox,QSpinBox { background:#24372f; color:white; padding:6px; border:1px solid #52695d; border-radius:5px; }
      QTableWidget { background:#17251f; gridline-color:#344b42; }
    )CSS");
    auto *tabs = new QTabWidget;
    server_ = new ServerTab; player_ = new PlayerTab;
    auto *home = new QWidget; auto *homeLay = new QVBoxLayout(home); homeLay->setContentsMargins(42,35,42,35); homeLay->setSpacing(18);
    auto *brand = new QLabel("ARENA <span style='color:#d7aa43'>COMBAT</span>"); brand->setTextFormat(Qt::RichText); brand->setStyleSheet("font-size:38px;font-weight:900;letter-spacing:2px;");
    auto *sub = new QLabel("TACTICAL TOP-DOWN ACTION  |  OPERATING SYSTEMS LAB EDITION"); sub->setStyleSheet("color:#9db6a8;font-size:12px;letter-spacing:2px;");
    auto *hero = new QLabel("Choose your battlefield"); hero->setStyleSheet("font-size:25px;font-weight:800;margin-top:22px;");
    auto *desc = new QLabel("Fight server-controlled AI opponents or connect human players to the same authoritative arena server.\\nUse cover, switch weapons, collect health and race to five eliminations."); desc->setWordWrap(true); desc->setStyleSheet("color:#b6c8be;font-size:14px;line-height:1.5;");
    auto *single = new QPushButton("SINGLE PLAYER  ·  VS AI"); single->setMinimumHeight(62); single->setStyleSheet("font-size:16px;background:#b58a2c;");
    auto *multi = new QPushButton("MULTIPLAYER  ·  HUMAN MATCH"); multi->setMinimumHeight(62); multi->setStyleSheet("font-size:16px;background:#315d48;color:white;");
    auto *serverBtn = new QPushButton("OPEN SERVER CONTROL"); auto *playerBtn = new QPushButton("OPEN PLAYER CLIENT");
    auto *note = new QLabel("AI difficulty: select Easy / Normal / Hard in Server Control before starting.\\nControls: Arrow keys move/aim · Space fire · Q/E switch weapon · Click arena to focus."); note->setWordWrap(true); note->setStyleSheet("background:#1b2b25;border:1px solid #344b42;border-radius:8px;padding:14px;color:#c5d5cc;");
    homeLay->addWidget(brand); homeLay->addWidget(sub); homeLay->addSpacing(25); homeLay->addWidget(hero); homeLay->addWidget(desc); homeLay->addSpacing(12); homeLay->addWidget(single); homeLay->addWidget(multi);
    auto *quick = new QHBoxLayout; quick->addWidget(serverBtn); quick->addWidget(playerBtn); homeLay->addLayout(quick); homeLay->addWidget(note); homeLay->addStretch();
    auto *lab = new QWidget; auto *labLay = new QVBoxLayout(lab); labLay->setContentsMargins(28,28,28,28);
    auto *labTitle = new QLabel("OPERATING SYSTEMS LAB CONSOLE"); labTitle->setStyleSheet("font-size:24px;font-weight:900;color:#e3b94e;");
    auto *labText = new QLabel("<b>Verified source modules in this archive</b><br>Member 1: server processes, fork/exec room workers, signals, threads, mutexes, semaphores and RR/SJF command scheduling.<br><br>Member 2: client sender/receiver threads, replay recorder process, bounded command queue, FIFO/LRU tile cache.<br><br>Shared extra feature: room process groups with pause/resume/end controls and benchmark.<br><br>xv6: supplied priority scheduling and CPU accounting patches with priotest/cputest sources.<br><br><b style='color:#e3b94e'>Submission warning:</b> the supplied report identifies only two members and two module directories. The university instructions require module3 and three integrated tabs. Confirm the third member's assigned brief with your instructor; this package does not invent or falsely claim that missing module.");
    labText->setWordWrap(true); labText->setStyleSheet("font-size:15px;line-height:1.7;background:#1b2b25;border:1px solid #344b42;border-radius:8px;padding:20px;"); labLay->addWidget(labTitle); labLay->addWidget(labText); labLay->addStretch();
    tabs->addTab(home,"Main Menu"); tabs->addTab(server_,"Server / AI"); tabs->addTab(player_,"Player Client"); tabs->addTab(lab,"OS Lab");
    connect(single,&QPushButton::clicked,this,[tabs]{tabs->setCurrentIndex(1);});
    connect(multi,&QPushButton::clicked,this,[tabs]{tabs->setCurrentIndex(1);});
    connect(serverBtn,&QPushButton::clicked,this,[tabs]{tabs->setCurrentIndex(1);});
    connect(playerBtn,&QPushButton::clicked,this,[tabs]{tabs->setCurrentIndex(2);});
    setCentralWidget(tabs);
    connect(&sigTimer_, &QTimer::timeout, this, [this] {      /* Ctrl+C: every module stops cleanly */
        if (g_sigint) { shutdownAll(); QApplication::quit(); }
    });
    sigTimer_.start(100);
}

void MainWindow::shutdownAll()
{
    player_->shutdown();     /* client first: leaves the room, reaps replay_recorder */
    server_->shutdown();     /* then the server: kills + reaps the room processes, removes /tmp/g7_* FIFOs */
}

void MainWindow::closeEvent(QCloseEvent *e) { shutdownAll(); e->accept(); }
