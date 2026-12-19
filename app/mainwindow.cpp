#include "mainwindow.h"
#include "server_tab.h"
#include "player_tab.h"
#include <QApplication>
#include <QCloseEvent>
#include <QTabWidget>
#include <csignal>

volatile sig_atomic_t g_sigint = 0;      /* set by the SIGINT handler in main.cpp */

MainWindow::MainWindow()
{
    setWindowTitle("Multiplayer Arena Game (G7)");
    resize(760, 820);
    auto *tabs = new QTabWidget;
    server_ = new ServerTab; player_ = new PlayerTab;
    tabs->addTab(server_, "Server (Member 1)");
    tabs->addTab(player_, "Player (Member 2)");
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
