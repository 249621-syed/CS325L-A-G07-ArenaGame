#include "cmdsched.h"
#include <stdlib.h>

int cmd_cost(int cmd)
{
    switch (cmd) {
    case CMD_SHOOT: return 3;
    case CMD_JOIN:
    case CMD_LEAVE: return 5;
    default: return 1;      /* a move */
    }
}

/* qsort is not stable, so SJF sorts (cost, arrival index) pairs */
typedef struct { QCmd q; int idx; } Item;
static int by_cost_idx(const void *a, const void *b)
{
    const Item *x = a, *y = b;
    if (x->q.cost != y->q.cost) return x->q.cost - y->q.cost;
    return x->idx - y->idx;
}

double sched_order(int policy, const QCmd *in, int n, QCmd *out)
{
    if (n <= 0) return 0;
    if (policy == POLICY_SJF) {
        Item *it = malloc(sizeof(Item) * n);
        for (int i = 0; i < n; i++) { it[i].q = in[i]; it[i].idx = i; }
        qsort(it, n, sizeof(Item), by_cost_idx);
        for (int i = 0; i < n; i++) out[i] = it[i].q;
        free(it);
    } else {
        /* Round Robin: one command from each player in turn (player ids ascending);
         * the commands of one player keep their arrival order. Ids are 0..31. */
        char *used = calloc(n, 1);
        int k = 0;
        while (k < n)
            for (int pid = 0; pid < MAX_PLAYERS; pid++)
                for (int i = 0; i < n; i++)
                    if (!used[i] && in[i].c.player == pid) { out[k++] = in[i]; used[i] = 1; break; }
        free(used);
    }
    double wait = 0, total = 0;     /* command i waits for the cost of all commands before it */
    for (int i = 0; i < n; i++) { total += wait; wait += out[i].cost; }
    return total / n;
}
