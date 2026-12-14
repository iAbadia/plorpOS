#include "player.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>

bool allowed(const Player *p,const char *verb,const char *arg) {
    if (!p->logged || !p->active) return false;
    if (!strcmp(verb,"seek")) {
        if (!p->seek || !arg || !*arg || arg[strspn(arg,"0123456789")]) return false;
        errno=0;
        long long target=strtoll(arg,NULL,10);
        return !errno && target<=p->duration;
    }
    if (arg) return false;
    if (!strcmp(verb,"play")) return p->can_play;
    if (!strcmp(verb,"pause")) return p->can_pause;
    if (!strcmp(verb,"next")) return p->next;
    if (!strcmp(verb,"prev")) return p->prev;
    return false;
}
