#include "../src/wifi_menu.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
int wifi_known(wifi_net *n,int max){return 0;}
bool wifi_scan_start(void){return false;}
int wifi_scan_poll(void){return -1;}
int wifi_scan_take(wifi_net *n,int max){return 0;}
wifi_state wifi_status(char *s,int n,char *ip,int cap){return WIFI_OFF;}
ts_state ts_status(char *ip,size_t n,char *url,size_t len){return TS_OFF;}
int main(void){
    wifi_ui w={.services=true};
    const char *heading;
    menu_row rows[64];
    assert(wifi_build(&w,rows,64,&heading)==NS_ROWS);
    assert(!strcmp(heading,"Network Services"));
    assert(rows[NS_ROW_SPOTIFY].live);
    assert(!strcmp(rows[NS_ROW_SPOTIFY].label,"Spotify"));
    assert(!strcmp(rows[NS_ROW_SPOTIFY].value,"off"));
    w.spotify=true;
    w.connected=true;
    strcpy(w.conn,"Connected");
    assert(wifi_build(&w,rows,64,&heading)==NS_ROWS+2);
    assert(!strcmp(rows[NS_ROW_SPOTIFY].value,"on"));
    puts("Rotate Spotify switch passed");
}
