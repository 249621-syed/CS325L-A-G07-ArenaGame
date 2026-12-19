#include "mainwindow.h"
#include <QApplication>
#include <csignal>
#include <cstring>

extern volatile sig_atomic_t g_sigint;
static void onSigint(int) { g_sigint = 1; }

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    if (qgetenv("G7_BIN").isEmpty())                       /* match_worker etc. are next to this program */
        qputenv("G7_BIN", QApplication::applicationDirPath().toLocal8Bit());
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = onSigint;
    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    MainWindow w;
    w.show();
    return app.exec();
}
