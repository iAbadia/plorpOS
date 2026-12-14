#include "player.h"
#include "rajson.h"
#include <string.h>

static jsv get(jsv v, const char *key) {
    jsv out = {0};
    if (v.b) js_member(v,key,&out);
    return out;
}
static double number(jsv v) { return v.b ? js_num(v) : 0; }
static bool yes(jsv v) { return v.b && js_is_true(v); }
#define readstr(v,k,d) do { jsv s_ = get(v,k); if(s_.b) js_str(s_,d,sizeof(d)); } while(0)

int64_t player_position(const Player *p, int64_t now) {
    double ms = p->position;
    if (p->playing && now > p->sampled) ms += (now-p->sampled)*p->speed;
    return ms < 0 ? 0 : ms > p->duration ? p->duration : (int64_t)ms;
}

bool player_event(Player *p, const char *line, int64_t wall, int64_t mono) {
    jsv root = js_root(line,strlen(line));
    char type[40]={0};
    readstr(root,"type",type);
    if (!strcmp(type,"auth_state")) {
        bool logged=yes(get(root,"logged_in"));
        if (!logged) *p=(Player){0};
        p->logged=logged;
        p->active=logged && yes(get(root,"is_active"));
        if (!p->active) p->playing=false;
        return true;
    }
    if (!strcmp(type,"queue_changed")) { p->queue_revision++; return true; }
    if (strcmp(type,"playback_state")) return false;
    Player n={.logged=true,.active=yes(get(root,"is_active")),
              .sampled=mono,.queue_revision=p->queue_revision};
    readstr(root,"status",n.status);
    if (!n.status[0]) return false;
    n.playing=n.active && !strcmp(n.status,"playing");
    jsv d=get(get(root,"item"),"decorations"), it={0}, e;
    readstr(get(root,"item"),"uri",n.uri);
    readstr(get(d,"identity"),"name",n.title);
    readstr(get(get(get(get(d,"parent"),"entity"),"decorations"),"identity"),"name",n.album);
    jsv creators=get(d,"creators");
    while (creators.b && js_next(creators,&it,&e)) {
        char name[512]={0};
        readstr(get(get(get(e,"entity"),"decorations"),"identity"),"name",name);
        if (!name[0]) continue;
        if (strlen(n.artist)+strlen(name)+3 > sizeof n.artist) break;
        if (n.artist[0]) strcat(n.artist,", ");
        strcat(n.artist,name);
    }
    jsv covers=get(get(d,"visual_identity"),"cover");
    it=(jsv){0};
    while (covers.b && js_next(covers,&it,&e)) {
        char url[512]={0}, size[32]={0};
        readstr(e,"url",url);
        readstr(e,"size",size);
        const char prefix[]="https://i.scdn.co/image/";
        if (strncmp(url,prefix,sizeof prefix-1)) continue;
        const char *id=url+sizeof prefix-1;
        if (!*id || id[strspn(id,"0123456789abcdefABCDEF")]) continue;
        strcpy(n.cover,url);
        if (!strcmp(size,"default")) break;
    }
    jsv pos=get(root,"position"), actions=get(root,"available_actions");
    n.duration=number(get(get(d,"playback"),"duration_ms"));
    if (*n.uri && !strcmp(n.uri,p->uri)) {
        if (!*n.title) strcpy(n.title,p->title);
        if (!*n.album) strcpy(n.album,p->album);
        if (!*n.artist) strcpy(n.artist,p->artist);
        if (!*n.cover) strcpy(n.cover,p->cover);
        if (!n.duration) n.duration=p->duration;
    }
    n.position=number(get(pos,"position_ms"));
    n.speed=number(get(pos,"speed"));
    double age=wall-number(get(pos,"timestamp_ms"));
    if (n.playing && age>0 && age<86400000) n.position+=age*n.speed;
    n.position=player_position(&n,mono);
    n.can_pause=n.active && get(actions,"pause").b;
    n.can_play=n.active && get(actions,"play").b;
    n.next=n.active && get(actions,"skip_next").b;
    n.prev=n.active && get(actions,"skip_prev").b;
    n.seek=n.active && get(actions,"seek").b;
    *p=n;
    return true;
}
