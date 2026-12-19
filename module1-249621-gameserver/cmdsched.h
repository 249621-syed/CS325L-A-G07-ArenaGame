/* M6 (Member 1): order of player commands, Round Robin vs Shortest Job First. */
#ifndef CMDSCHED_H
#define CMDSCHED_H
#include "protocol.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { POLICY_RR = 0, POLICY_SJF = 1 };
typedef struct { InputCmd c; int cost; } QCmd;      /* cost = how long the command takes, in ms */
int cmd_cost(int cmd);
/* puts the n commands of one tick into run order, returns average wait (ms) of the batch */
double sched_order(int policy, const QCmd *in, int n, QCmd *out);
#ifdef __cplusplus
}
#endif
#endif
