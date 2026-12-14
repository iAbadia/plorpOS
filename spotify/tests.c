#include "player.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    Player p={0};
    assert(!player_event(&p,"{}",0,0));
    assert(player_event(&p,"{\"type\":\"playback_state\",\"is_active\":true,\"status\":\"playing\","
        "\"item\":{\"decorations\":{\"identity\":{\"name\":\"A\\u00e9\"},"
        "\"visual_identity\":{\"cover\":[{\"url\":\"https://example.org/image/a\"}]},"
        "\"playback\":{\"duration_ms\":5000}}},"
        "\"position\":{\"timestamp_ms\":1000,\"position_ms\":500,\"speed\":1},"
        "\"available_actions\":{\"pause\":{},\"skip_next\":{},\"seek\":{}}}",1200,42));
    assert(!strcmp(p.title,"A\xc3\xa9") && !p.cover[0]);
    assert(player_position(&p,1042)==1700 && player_position(&p,9999)==5000);
    assert(allowed(&p,"pause",NULL) && allowed(&p,"next",NULL));
    assert(!allowed(&p,"play",NULL) && !allowed(&p,"prev",NULL));
    assert(!allowed(&p,"volume","100") && !allowed(&p,"next","1"));
    assert(allowed(&p,"seek","2500") && !allowed(&p,"seek","5001"));
    assert(!allowed(&p,"seek","-1") && !allowed(&p,"seek","1;"));
    assert(player_event(&p,"{\"type\":\"queue_changed\"}",0,0));
    assert(p.queue_revision==1 && p.playing);
    assert(player_event(&p,"{\"type\":\"playback_state\",\"status\":\"paused\",\"is_active\":true,"
        "\"available_actions\":{\"play\":{},\"skip_prev\":{}}}",0,0));
    assert(!p.playing && !*p.title && allowed(&p,"play",NULL) && allowed(&p,"prev",NULL));
    assert(player_event(&p,"{\"type\":\"auth_state\",\"logged_in\":false}",0,0));
    assert(!p.logged && !allowed(&p,"play",NULL));
    assert(player_event(&p,"{\"type\":\"playback_state\",\"status\":\"playing\",\"item\":{\"uri\":\"a\",\"decorations\":{\"identity\":{\"name\":\"First\"}}}}",0,0));
    assert(player_event(&p,"{\"type\":\"playback_state\",\"status\":\"playing\",\"item\":{\"uri\":\"a\"}}",0,0));
    assert(!strcmp(p.title,"First"));
    assert(player_event(&p,"{\"type\":\"playback_state\",\"status\":\"playing\",\"item\":{\"uri\":\"b\"}}",0,0));
    assert(!*p.title);
    puts("Player and transport tests passed");
}
