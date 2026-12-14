#include "player.h"
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <time.h>
#include <errno.h>

static Player p;
static SDL_Renderer *r;
static SDL_Texture *art;
static TTF_Font *font[4];
static int focus=1,done,mock,dirty=1,fd=-1;
static pid_t trace,fetch,cmd;
static char requested[512],loaded[512],buf[1048576];
static size_t used;
static int64_t retry,notice,refresh,art_retry;
static int refreshes,art_tries;
static void stopchild(pid_t *pid);
static void resync(void){
    if(trace){close(fd);stopchild(&trace);}
    used=0;retry=0;
}
static int64_t ms(clockid_t c){
    struct timespec t; clock_gettime(c,&t);
    return t.tv_sec*1000LL+t.tv_nsec/1000000;
}
#define NOW ms(CLOCK_MONOTONIC)
#define WHITE 0xfafafa
#define DIM 0xaebbbe
#define GREEN 0x1ed760
static void color(int c){SDL_SetRenderDrawColor(r,c>>16,c>>8,c,255);}
static void box(int x,int y,int w,int h,int c){
    color(c); SDL_RenderFillRect(r,&(SDL_Rect){x,y,w,h});
}
static void disc(int x,int y,int rad,int c){
    color(c);
    for(int i=-rad;i<=rad;i++){
        int a=SDL_sqrt(rad*rad-i*i);
        SDL_RenderDrawLine(r,x-a,y+i,x+a,y+i);
    }
}
typedef struct { char str[1100]; int max,f,c,w,h; SDL_Texture *tex; } Label;
static Label labels[64];
static void label(int x,int y,int max,int f,int c,const char *str,int aligned){
    if(!*str)return;
    static unsigned next;
    for(int i=0;i<64;i++){
        Label *l=labels+i;
        if(l->tex && l->max==max && l->f==f && l->c==c && !strcmp(l->str,str)){
            SDL_RenderCopy(r,l->tex,NULL,&(SDL_Rect){aligned?x:x-l->w/2,y-l->h/2,l->w,l->h});
            return;
        }
    }
    char s[1104]; SDL_strlcpy(s,str,sizeof s);
    int w=0;
    if(TTF_SizeUTF8(font[f],s,&w,NULL)<0)return;
    if(w>max){
        size_t n=strlen(s);
        while(n && w>max){
            do n--; while(n && (s[n]&192)==128);
            strcpy(s+n,"...");
            TTF_SizeUTF8(font[f],s,&w,NULL);
        }
    }
    SDL_Surface *a=TTF_RenderUTF8_Blended(font[f],s,(SDL_Color){c>>16,c>>8,c,255});
    if(!a)return;
    SDL_Texture *t=SDL_CreateTextureFromSurface(r,a);
    Label *l=labels+(next++%64);
    SDL_DestroyTexture(l->tex);
    *l=(Label){.max=max,.f=f,.c=c,.w=a->w,.h=a->h,.tex=t};
    SDL_strlcpy(l->str,str,sizeof l->str);
    SDL_RenderCopy(r,t,NULL,&(SDL_Rect){aligned?x:x-a->w/2,y-a->h/2,a->w,a->h});
    SDL_FreeSurface(a);
}
static void text(int x,int y,int max,int f,int c,const char *str){
    label(x,y,max,f,c,str,0);
}
static void left(int x,int y,int max,int f,int c,const char *str){
    label(x,y,max,f,c,str,1);
}
static void tri(int x,int y,int d,int h,int c){
    color(c);
    for(int i=0;i<=h*3/2;i++){
        int a=h-i*2/3;
        SDL_RenderDrawLine(r,x+d*i,y-a,x+d*i,y+a);
    }
}
static void sample(void){
    for(int i=0;i<336;i++){
        double t=i/336.;
        box(192,70+i,336,1,((int)(115+140*t)<<16)+((int)(66+87*t)<<8)+131);
    }
    disc(360,219,83,0xffdc96);
    for(int i=0;i<336;i++){
        for(int j=0;j<3;j++){
            int y=259+j*46+22*SDL_sin(.022*i+2*j)+10*SDL_cos(.054*i+j);
            box(192+i,y,1,406-y,((int[]){0x754468,0x423559,0x1b203d})[j]);
        }
    }
    text(360,376,300,0,WHITE,"D U S K    /    0 1");
}
static void stamp(int x,int y,int64_t v){
    char s[32]; v/=1000;
    snprintf(s,sizeof s,"%lld:%02lld",(long long)v/60,(long long)v%60);
    text(x,y,90,0,DIM,s);
}
static const char *verb(int i){return i==0?"prev":i==2?"next":p.playing?"pause":"play";}
#include "browse.h"
#include "welcome.h"
static int64_t collapsing;
static void collapse(void){
    resume_list();collapsing=NOW;dirty=1;
}
static void expand(void){
    cancel_page();browsing=drag=pending=0;held=-1;collapsing=0;dirty=1;
}
static void draw(void){
    if(setup){welcome();return;}
    if(browsing){
        draw_page();
        int64_t elapsed=NOW-collapsing;
        if(!collapsing || elapsed>=210){collapsing=0;SDL_RenderPresent(r);return;}
        double t=elapsed/210.0;
        SDL_RenderSetViewport(r,&(SDL_Rect){0,(int)(720*t*(2-t)),720,720});
        moving=1;
    }
    for(int i=0;i<720;i++){
        int a=(720-i)*(720-i)/12500;
        box(0,i,720,1,((14+a/2)<<16)+((17+a)<<8)+20+a);
    }
    color(WHITE);
    for(int k=-2;k<=2;k++){
        SDL_RenderDrawLine(r,38,30+k,50,42+k);
        SDL_RenderDrawLine(r,50,42+k,62,30+k);
    }
    brand(360,35);
    text(163,35,138,0,DIM,"Select  Setup");
    text(625,35,172,1,GREEN,"X  Library");
    if(mock)sample();
    else if(p.active && art && !strcmp(loaded,p.cover))cover_image(art,192,70,336);
    else {
        box(192,70,336,336,0x233037);
        text(360,238,316,1,DIM,!trace?"Connecting...":!p.logged?(needs_pairing()?"Pair once in Devices":"Signing in..."):!p.active?"Ready to play":fetch?"Loading cover...":"Spotify");
    }
    text(360,446,640,3,WHITE,p.active && *p.title?p.title:cmd?"Starting playback...":"Your library");
    text(360,488,630,2,DIM,p.active && *p.artist?p.artist:"Press X to choose music");
    int64_t at=player_position(&p,NOW);
    int w=p.duration?at*608/p.duration:0;
    box(56,529,608,6,0x50585c);box(56,529,w,6,GREEN);
    disc(56+w,532,8,WHITE);
    stamp(78,560,at);stamp(642,560,p.duration);
    for(int i=0;i<3;i++){
        int x=360+(i-1)*152,y=630,ok=allowed(&p,verb(i),NULL);
        if(focus==i){disc(x,y,51,GREEN);disc(x,y,47,0x111618);}
        int c=ok?WHITE:0x606669;
        if(i==1){
            disc(x,y,41,c);
            if(p.playing){box(x-13,y-16,9,32,0x101416);box(x+4,y-16,9,32,0x101416);}
            else tri(x-10,y,1,19,0x101416);
        }else{
            int d=i-1;tri(x-11*d,y,d,15,c);box(x+14*d-2,y-15,5,31,c);
        }
    }
    if(NOW<notice)text(360,698,600,0,0xffb098,"Control unavailable");
    SDL_RenderSetViewport(r,NULL);
    SDL_RenderPresent(r);
}
static void stopchild(pid_t *pid){
    if(*pid>0){kill(-*pid,SIGKILL);waitpid(*pid,NULL,0);}
    *pid=0;
}
static pid_t child(char **args,int out){
    pid_t id=fork();
    if(!id){
        setpgid(0,0);
        if(out>=0)dup2(out,1);
        execvp(args[0],args);_exit(127);
    }
    if(id>0)setpgid(id,id);
    return id>0?id:0;
}
static void tick(void){
    int status;
    if(cmd && waitpid(cmd,&status,WNOHANG)>0){
        cmd=0;
        if(status)notice=NOW+2000;
        else {refresh=NOW+650;refreshes=0;}
        dirty=1;
    }
    if(fetch && waitpid(fetch,&status,WNOHANG)>0){
        fetch=0;
        if(!status && !strcmp(requested,p.cover)){
            SDL_DestroyTexture(art);art=IMG_LoadTexture(r,"cover.part");
            if(art){strcpy(loaded,requested);save_cover(requested);}else loaded[0]=0;
            fprintf(stderr,"display: artwork=%d title=%d artist=%d duration=%d\n",
                    art!=NULL,!!*p.title,!!*p.artist,p.duration>0);
        }
        if((status || !art) && art_tries<3)art_retry=NOW+1000*art_tries;
        unlink("cover.part");dirty=1;
    }
    if(art_retry && NOW>=art_retry){art_retry=0;requested[0]=0;}
    if(refresh && NOW>=refresh){
        refresh=0;refreshes++;resync();
    }
    if(!trace && NOW>=retry){
        int f[2];retry=NOW+3000;
        if(pipe2(f,O_CLOEXEC))return;
        trace=child((char*[]){"./soloist","ctl","--ws","127.0.0.1:8765","trace",NULL},f[1]);
        close(f[1]);fd=f[0];fcntl(fd,F_SETFL,O_NONBLOCK);
        if(!trace){close(fd);return;}
    }
    if(!trace)return;
    ssize_t n=read(fd,buf+used,sizeof buf-used-1);
    if(n<0 && (errno==EAGAIN || errno==EINTR))goto cover;
    if(n<=0){
        close(fd);stopchild(&trace);used=0;retry=NOW+3000;
        p=(Player){0};dirty=1;requested[0]=0;return;
    }
    used+=n;buf[used]=0;
    char *start=buf,*end;
    while((end=strchr(start,'\n'))){
        *end=0;char *json=strchr(start,'{');
        Player before=p;
        if(json && player_event(&p,json,ms(CLOCK_REALTIME),NOW)){
            dirty=1;
            if(strcmp(before.uri,p.uri)){
                refreshes=0;art_tries=0;art_retry=0;
            }
            if(p.active && *p.status && (!*p.title || !*p.cover || !*p.artist || !*p.album)
               && !refresh && refreshes<5)
                refresh=NOW+(400<<refreshes);
        }
        start=end+1;
    }
    used-=start-buf;memmove(buf,start,used);
cover:
    if(strcmp(requested,p.cover)){
        stopchild(&fetch);strcpy(requested,p.cover);
        if(*p.cover && strcmp(loaded,p.cover)){
            SDL_Texture *hit=disk_art(requested);
            if(hit){
                SDL_DestroyTexture(art);art=hit;strcpy(loaded,requested);dirty=1;return;
            }
            art_tries++,fetch=child((char*[]){"curl","-q","-fsS","--max-time","8","--max-filesize","2097152","-o","cover.part",requested,NULL},-1);
        }
    }
}
static void action(int i,int x){
    char arg[32];snprintf(arg,sizeof arg,"%lld",(long long)(p.duration*(x-56)/608));
    const char *v=i==3?"seek":verb(i);
    if(cmd || !allowed(&p,v,i==3?arg:NULL)){notice=NOW+1500;return;}
    if(mock){
        p.position=i==3?atoll(arg):player_position(&p,NOW);p.sampled=NOW;
        if(i==1)p.playing=!p.playing;
    }else cmd=child((char*[]){"sh","control.sh",(char*)v,i==3?arg:NULL,NULL},-1);
}
static void input(SDL_Event e){
    dirty=1;
    if(e.type==SDL_QUIT)done=1;
    if(e.type==SDL_JOYBUTTONUP && e.jbutton.button==held)held=-1;
    if(e.type==SDL_KEYUP || (e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST))held=-1;
    static int on_cover,start_x,start_y;
    if(e.type==SDL_MOUSEBUTTONDOWN){
        start_x=e.button.x;start_y=e.button.y;
        on_cover=!setup && !browsing && start_x>=192 && start_x<528 && start_y>=70 && start_y<406;
    }
    if(e.type==SDL_MOUSEBUTTONUP && on_cover){
        on_cover=0;
        int dy=e.button.y-start_y;
        if(!setup && !browsing && dy>=55 && dy>abs(e.button.x-start_x))collapse();
        return;
    }
    if(browsing && touch_list(e))return;
    if(e.type==SDL_MOUSEBUTTONUP){
        int x=e.button.x,y=e.button.y;
        if(setup){
            if(y<85 && x<145)setup=0;
            else if(y>=620 && y<=688 && x>=120 && x<=600)welcome_action();
            return;
        }
        if(!browsing && y<75 && x>=100 && x<245){setup=1;return;}
        if(browsing && y>=636){
            if(x>=548 && x<624 && p.active)action(1,0);else expand();
            return;
        }
        if(browsing){browse_input(-1,x,y);return;}
        if(y<78 && (x>520 || x<100)){collapse();return;}
        if(x>=56 && x<=664 && y>=508 && y<=556)action(3,x);
        for(int i=0;i<3;i++)if(abs(x-208-i*152)<60 && abs(y-630)<58){focus=i;action(i,0);}
    }
    int b=-1;
    enum { PAD_X=2, PAD_Y=3, PAD_SELECT=8 }; // Rotate SDL joystick: north, west, Select
    if(e.type==SDL_JOYBUTTONDOWN)b=e.jbutton.button;
    if(e.type==SDL_KEYDOWN && !e.key.repeat){
        switch(e.key.keysym.sym){
        case SDLK_ESCAPE:case SDLK_BACKSPACE:b=1;break;
        case SDLK_TAB:b=PAD_SELECT;break;
        case SDLK_x:b=PAD_X;break;case SDLK_y:b=PAD_Y;break;case SDLK_UP:b=12;break;case SDLK_DOWN:b=13;break;
        case SDLK_LEFT:b=14;break;case SDLK_RIGHT:b=15;break;
        case SDLK_RETURN:b=0;break;case SDLK_SPACE:b=9;break;
        default:break;
        }
    }
    if(setup){
        if(b==1 || b==PAD_SELECT)setup=0;
        else if(b==0)welcome_action();
        return;
    }
    if(b==PAD_SELECT && !browsing){setup=1;return;}
    if(b==PAD_X){if(browsing)expand();else collapse();return;}
    if(b==PAD_Y){
        if(browsing && playlist())cycle_order();
        return;
    }
    if(browsing && b==9){action(1,0);return;}
    if(browsing){
        if((b==12 || b==13)){held=b;repeat_at=NOW+350;}
        else if(b>=0)held=-1;
        browse_input(b,-1,-1);return;
    }
    if(b==1)done=1;
    if(b==14)focus=(focus+2)%3;
    if(b==15)focus=(focus+1)%3;
    if(b==0)action(focus,0);
    if(b==9)action(1,0);
    if(b==4 || b==5)action(b==4?0:2,0);
}
int main(int argc,char **argv){
    if(argc==2 && !strcmp(argv[1],"--check-library")){
        disk_open();
        for(int t=0;t<3;t++){
            open_tab(t);
            for(int depth=0;depth<2;depth++){
                while(reader>=0){poll_page();SDL_Delay(20);}
                printf("%s level=%d rows=%d more=%d error=%s\n",tabs[t],depth,nrows,more,problem);
                if((depth || t==1) && more && !*problem){
                    int before=nrows;
                    fetch_more();
                    while(reader>=0){poll_page();SDL_Delay(20);}
                    printf("appended=%d error=%s\n",nrows-before,problem);
                }
                if(depth || t==1 || !nrows || !*rows[0].uri)break;
                if(strncmp(rows[0].uri,"spotify:playlist:",17) && strncmp(rows[0].uri,"spotify:album:",14))break;
                select_row();
            }
        }
        return 0;
    }
    int test=argc>1 && !strcmp(argv[1],"--test");
    int shot=argc>1 && !strcmp(argv[1],"--preview");
    mock=test || shot || (argc>1 && !strcmp(argv[1],"--mock"));
    disk_open();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"1");
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_JOYSTICK) || TTF_Init())goto fail;
    SDL_Window *win=SDL_CreateWindow("Now Playing",0,0,720,720,mock?0:SDL_WINDOW_FULLSCREEN_DESKTOP);
    if(!win || !(r=SDL_CreateRenderer(win,-1,0)))goto fail;
    logo=IMG_LoadTexture(r,"brand.png");
    SDL_RenderSetLogicalSize(r,720,720);SDL_ShowCursor(0);
    SDL_Joystick *pad=SDL_NumJoysticks()?SDL_JoystickOpen(0):NULL;
    for(int i=0;i<4;i++){
        font[i]=TTF_OpenFont(getenv("RG_FONT")?getenv("RG_FONT"):mock?"../res/fonts/lato.ttf":"/mnt/SDCARD/plorpOS/lato.ttf",(int[]){19,24,27,36}[i]);
        if(!font[i])goto fail;
        if(i==3 || i==1)TTF_SetFontStyle(font[i],TTF_STYLE_BOLD);
    }
    if(mock)p=(Player){.logged=true,.active=true,.playing=true,.can_play=true,.can_pause=true,.next=true,.prev=true,.seek=true,.uri="spotify:track:test1",.title="After the Sun",.artist="Valley Radio",.duration=213000,.position=82000,.speed=1,.sampled=NOW};
    setup=(!mock && (!key_ready() || !library_ready())) || (shot && argc>2 && !strcmp(argv[2],"setup"));
    if(shot && argc>2 && !setup){
        open_tab(!strcmp(argv[2],"albums")?2:!strcmp(argv[2],"liked")?1:0);
        if(!strcmp(argv[2],"tracks") || !strcmp(argv[2],"sort"))select_row();
        if(!strcmp(argv[2],"sort")){
            cycle_order();for(int i=0;i<4;i++)scroll_tick();
        }
    }
    int check=argc==2 && !strcmp(argv[1],"--check-art");
    if(check){
        open_tab(0);
        while(reader>=0){poll_page();SDL_Delay(20);}
        int expected=0,loaded_count=0;
        for(int i=0;i<SDL_min(nrows,6);i++)expected+=!!*rows[i].cover;
        int64_t deadline=NOW+20000;
        do {
            poll_covers();loaded_count=0;
            for(int i=0;i<SDL_min(nrows,6);i++)loaded_count+=thumbnail(rows[i].cover)!=NULL;
            SDL_Delay(30);
        }while(loaded_count<expected && NOW<deadline);
        printf("rows=%d covers=%d decoded=%d logo=%d\n",nrows,expected,loaded_count,logo!=NULL);
        printf("list_hits=%d art_hits=%d cache_bytes=%zu\n",page_hits,art_hits,disk_bytes);
        done=1;
    }
    if(test){
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=50,.y=35}});
        if(done || !browsing)return 21;
        draw();
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=150,.y=666}});
        if(browsing)return 22;
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONDOWN,.x=300,.y=260}});
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=330,.y=630}});
        if(!browsing || !p.playing || done)return 23;
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=586,.y=675}});
        if(!browsing || p.playing)return 24;
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=586,.y=675}});
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=663,.y=675}});
        if(browsing || !p.playing)return 32;
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=3}});
        if(browsing || setup)return 33;
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=2}});
        if(!browsing || setup)return 34;
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=44,.y=43}});
        if(!browsing)return 35;
        for(int k=0;k<4;k++){
            int x=k<2?510:110, end=k<2?110:510, y=k%2?110:311;
            input((SDL_Event){.button={.type=SDL_MOUSEBUTTONDOWN,.x=x,.y=y}});
            input((SDL_Event){.motion={.type=SDL_MOUSEMOTION,.x=(x+end)/2,.y=y+19}});
            input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=end,.y=y+23}});
            input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=3}});
            if(tab!=(int[]){1,2,1,0}[k] || !browsing || *collection || drag || scroll_px)return 36;
        }
        open_tab(2);select_row();
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=3}});
        if(!browsing || !*collection || requested_order)return 37;
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=2}});
        if(browsing)return 38;
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=8}});
        if(!setup)return 12;
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=3}});
        if(!setup)return 39;
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=0}});
        if(setup)return 13;
        if(!browsing || nrows!=24)return 7;
        browse_input(13,-1,-1);browse_input(0,-1,-1);
        if(!*collection || indexrow!=-1)return 8;
        draw_page();browse_input(-1,650,594);
        if(browsing || indexrow!=6)return 14;
        resume_list();browse_input(3,-1,-1);browse_input(5,-1,-1);browse_input(15,-1,-1);
        if(!browsing || indexrow!=6 || !*collection)return 15;
        indexrow=0;draw_page();browse_input(13,-1,-1);draw_page();
        if(!moving || highlight<=153 || highlight>=221)return 16;
        for(int i=0;i<52;i++){step_row(1);scroll_tick();draw_page();}
        if(nrows!=53 || indexrow!=52 || target_px!=46*ROW_H || more)return 17;
        for(int i=0;i<52;i++)step_row(-1);
        if(indexrow || target_px)return 18;
        scroll_px=0;
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONDOWN,.x=210,.y=510}});
        input((SDL_Event){.motion={.type=SDL_MOUSEMOTION,.x=210,.y=333}});
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=210,.y=333}});
        if(!browsing || target_px!=204 || drag)return 19;
        indexrow=31;target_px=27*ROW_H;select_row();resume_list();
        if(!browsing || indexrow!=31 || target_px!=27*ROW_H)return 20;
        for(int k=1;k<=6;k++){
            input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=3}});
            if(order!=k%6 || toast_until<=NOW || !browsing)return 25;
            for(int i=1;i<nrows;i++)if(compare_rows(rows+i-1,rows+i)>0)return 26;
        }
        if(rows[52].number!=53)return 27;
        back_page();if(indexrow!=1 || *collection)return 9;
        browse_input(5,-1,-1);if(tab!=1)return 10;
        browse_input(7,-1,-1);if(tab!=2)return 28;
        browse_input(4,-1,-1);if(tab!=1)return 29;
        browse_input(6,-1,-1);if(tab!=0)return 30;
        select_row();cycle_order();
        for(int i=0;i<4;i++)scroll_tick();
        if(more || nrows!=53 || order!=1 || strcmp(rows[0].name,"After the Sun"))return 31;
        back_page();
        browse_input(15,-1,-1);if(tab!=1 || target_px!=0)return 11;
        back_page();
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=15}});
        if(focus!=2)return 2;
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=14}});
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=0}});
        if(p.playing || focus!=1)return 3;
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=360,.y=532}});
        if(p.position!=106500)return 4;
        input((SDL_Event){.button={.type=SDL_MOUSEBUTTONUP,.x=360,.y=630}});
        if(!p.playing)return 5;
        input((SDL_Event){.jbutton={.type=SDL_JOYBUTTONDOWN,.button=1}});
        if(!done)return 6;
        puts("Input tests passed");
    }
    fprintf(stderr,"controller=%d\n",pad!=NULL);
    int64_t next=0;
    while(!done){
        SDL_Event e;while(SDL_PollEvent(&e))input(e);
        if(!mock)tick();
        poll_page();scroll_tick();poll_covers();
        if(dirty || moving || NOW>=next){moving=0;draw();dirty=0;next=NOW+250;}
        if(shot){
            SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,720,720,32,SDL_PIXELFORMAT_ARGB8888);
            if(!s || SDL_RenderReadPixels(r,NULL,s->format->format,s->pixels,s->pitch) || IMG_SavePNG(s,setup?"setup.png":order?"sort.png":*collection?"tracks.png":tab==2?"albums.png":tab==1?"liked.png":browsing?"library.png":"preview.png"))goto fail;
            SDL_FreeSurface(s);break;
        }
        SDL_Delay(moving?16:32);
    }
    cancel_page();stopchild(&trace);stopchild(&fetch);stopchild(&cmd);
    discard(rows,nrows);discard(saved.rows,saved.nrows);
    close_covers();
    if(disk>=0)close(disk);
    for(int i=0;i<64;i++)SDL_DestroyTexture(labels[i].tex);
    if(!mock && !check)unlink("cover.part");
    if(pad)SDL_JoystickClose(pad);
    for(int i=0;i<4;i++)TTF_CloseFont(font[i]);
    SDL_DestroyTexture(art);SDL_DestroyRenderer(r);SDL_DestroyWindow(win);TTF_Quit();SDL_Quit();return 0;
fail:
    fprintf(stderr,"%s\n",SDL_GetError());return 1;
}
