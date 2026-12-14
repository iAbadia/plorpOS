#include "player.h"
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <time.h>
static int64_t ms(clockid_t clock) {
    struct timespec t;
    clock_gettime(clock,&t);
    return t.tv_sec*1000LL+t.tv_nsec/1000000;
}
int main(int argc,char **argv) {
    static char line[1024*1024];
    Player p={0};
    while (fgets(line,sizeof line,stdin)) {
        if (!strchr(line,'\n') && !feof(stdin)) {
            int c;
            do c=getchar(); while(c!=EOF && c!='\n');
            continue;
        }
        char *event=strchr(line,'{');
        if (!event || !player_event(&p,event,ms(CLOCK_REALTIME),ms(CLOCK_MONOTONIC))) continue;
        if (argc>1 && !strcmp(argv[1],"command")) {
            if (argc<3 || argc>4 || !allowed(&p,argv[2],argc==4?argv[3]:NULL)) return 2;
            execlp("timeout","timeout","5","./soloist","ctl","--ws","127.0.0.1:8765",
                   argv[2],argc==4?argv[3]:NULL,(char *)NULL);
            return 3;
        }
        if (argc==2 && !strcmp(argv[1],"cover")) {
            if (*p.cover) { puts(p.cover); return 0; }
            continue;
        }
        printf("login=%d active=%d playing=%d title=%d artist=%d album=%d art=%d timing=%d play=%d pause=%d next=%d prev=%d seek=%d queue_rev=%u\n",
            p.logged,p.active,p.playing,!!*p.title,!!*p.artist,!!*p.album,!!*p.cover,p.duration>0,
            p.can_play,p.can_pause,p.next,p.prev,p.seek,p.queue_revision);
        fflush(stdout);
    }
    return argc>1 || (!*p.status && !p.queue_revision);
}
