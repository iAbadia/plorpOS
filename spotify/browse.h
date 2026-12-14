#include "rajson.h"
static pid_t child(char **args,int out);
#include "covers.h"
static int browsing,tab,indexrow,saved_row,nrows,more,reader=-1;
static int cursor,total,scroll_px,target_px,held=-1,drag,origin,anchor,pending;
static int64_t repeat_at;
static pid_t worker;
static char collection[128],heading[1024],problem[256],response[262144];
static size_t received;
static const char *tabs[]={"Playlists","Liked Songs","Saved Albums"};
typedef struct {char *name,*by,*uri,*cover,*album,*added; int rated,number; int64_t duration;} Row;
static Row *rows,parentrow;
static int capacity;
static struct {
    Row *rows;
    int nrows,capacity,cursor,total,more,scroll;
} saved;
static void discard(Row *items,int count){
    for(int i=0;i<count;i++)free(items[i].name);
    free(items);
}
static int append(const char *name,const char *by,const char *uri,const char *cover,const char *album,const char *added,int rated,int64_t duration,int number){
    if(nrows==capacity){
        int cap=capacity?capacity*2:32;
        Row *next=realloc(rows,cap*sizeof *rows);
        if(!next)return 0;
        rows=next;capacity=cap;
    }
    char *data=malloc(strlen(name)+strlen(by)+strlen(uri)+strlen(cover)+strlen(album)+strlen(added)+6);
    if(!data)return 0;
    Row *row=&rows[nrows++];
    row->name=strcpy(data,name);
    row->by=strcpy(row->name+strlen(name)+1,by);
    row->uri=strcpy(row->by+strlen(by)+1,uri);
    row->cover=strcpy(row->uri+strlen(uri)+1,cover);
    row->album=strcpy(row->cover+strlen(cover)+1,album);
    row->added=strcpy(row->album+strlen(album)+1,added);
    row->rated=rated;row->duration=duration;row->number=number;
    return 1;
}
enum {VISIBLE=7, ROW_H=68, LIST_HEIGHT=VISIBLE*ROW_H};
static int highlight=-1,order,requested_order;
static int64_t toast_until;
static const char *orders[]={"Playlist","Title","Artist","Album","Recently added","Duration"};
static const char *toast;
static int playlist(void){return *collection && tab==0;}
static void order_notice(const char *message){
    toast=message;toast_until=NOW+1550;dirty=1;
}
static int compare_rows(const void *av,const void *bv){
    const Row *a=av,*b=bv;
    int diff=0;
    switch(order){
    case 1:diff=SDL_strcasecmp(a->name,b->name);break;
    case 2:diff=SDL_strcasecmp(a->by,b->by);break;
    case 3:diff=SDL_strcasecmp(a->album,b->album);break;
    case 4:diff=strcmp(b->added,a->added);break;
    case 5:diff=(a->duration>b->duration)-(a->duration<b->duration);break;
    }
    return diff?diff:a->number-b->number;
}
static void apply_order(void){
    order=requested_order;
    if(nrows>1)qsort(rows,nrows,sizeof *rows,compare_rows);
    indexrow=nrows?0:-1;highlight=-1;scroll_px=target_px=drag=pending=0;
    held=-1;order_notice(orders[order]);
}
static void cycle_order(void){
    requested_order=(requested_order+1)%SDL_arraysize(orders);
    held=-1;
    if(!requested_order || (!more && !worker && !*problem))apply_order();
    else order_notice(orders[requested_order]);
}

static void cancel_page(void){
    stopchild(&worker);
    if(reader>=0)close(reader);
    reader=-1;
}
static char page_key[176];
static int revalidating,first_batch;
static void field(jsv v,const char *key,char *s,size_t size);
static void consume_page(void){
    response[received]=0;
    jsv root=js_root(response,received),arr,it={0},v;
    field(root,"error",problem,sizeof problem);
    int base=cursor;
    if(js_member(root,"offset",&v))base=js_int(v);
    if(js_member(root,"total",&v))total=js_int(v);
    if(js_member(root,"rows",&arr)){
        int count=0;
        while(count<24 && js_next(arr,&it,&v)){
            char name[1024],by[1024],uri[128],cover[1024],album[1024],added[48];
            jsv value;
            field(v,"album",album,sizeof album);
            field(v,"added",added,sizeof added);
            field(v,"cover",cover,sizeof cover);
            int rated=js_member(v,"explicit",&value) && js_is_true(value);
            int64_t duration=js_member(v,"duration",&value)?js_int(value):0;
            field(v,"title",name,sizeof name);
            field(v,"sub",by,sizeof by);
            field(v,"uri",uri,sizeof uri);
            if(!append(name,by,uri,cover,album,added,rated,duration,base+1+count)){
                more=0;strcpy(problem,"Out of memory");return;
            }
            count++;
        }
        more=js_member(root,"more",&v) && js_is_true(v);
        cursor=js_member(root,"cursor",&v)?js_int(v):base+count;
        if(cursor<=base || cursor>100000)more=0;
    }else if(!*problem)strcpy(problem,"Library unavailable");
}
static void fetch_more(void){
    if(worker || !more)return;
    received=0;problem[0]=0;dirty=1;
    if(mock){
        const char *names[]={"Long Way Home","Morning Radio","Night Swim","Sunday Session","Road Trip","After Hours"};
        const char *songs[]={"The Crossing","After the Sun","Blue Hour","Satellite","Slow Motion","On the Horizon"};
        const char *artists[]={"Elio West","Valley Radio","Juno Lane","Soft Atlas","Alba Grey","Westbound"};
        int tracks=*collection || tab==1;
        total=tracks?53:29;
        int end=SDL_min(cursor+24,total);
        for(;cursor<end;cursor++){
            int i=cursor%6;
            char by[128],uri[128];
            if(tracks || tab==2)strcpy(by,artists[i]);
            else snprintf(by,sizeof by,"%s \xc2\xb7 %d tracks",artists[i],32+17*i);
            snprintf(uri,sizeof uri,"spotify:%s:test%d",tracks?"track":tab==2?"album":"playlist",cursor);
            char demo[64];
            snprintf(demo,sizeof demo,"Session %02d",cursor);
            const char *name=cursor>6?demo:cursor==6?(tracks?"Northern Light":"Open Roads"):tracks?songs[i]:names[i];
            if(!append(name,by,uri,"",names[i],i?"2025":"2026",tracks && i==3,tracks?196000+17000*i:0,cursor+1))break;
        }
        more=cursor<total;return;
    }
    int f[2];char num[16];snprintf(num,sizeof num,"%d",cursor);
    first_batch=cursor==0;revalidating=0;
    snprintf(page_key,sizeof page_key,"%s%s/%s",playlist()?"v2/":"",*collection?collection:tabs[tab],num);
    size_t size;
    int stale=0;
    void *data=read_bytes('p',page_key,&size,&stale);
    if(data && size<sizeof response){
        memcpy(response,data,size);received=size;free(data);
        consume_page();page_hits++;
        if(!stale)return;
        revalidating=1;received=0;
    }else free(data);
    if(pipe2(f,O_CLOEXEC)){strcpy(problem,"Cannot load library");return;}
    worker=child((char*[]){"timeout","20","python3","library.py",*collection?collection:(char*)tabs[tab],num,"scroll",NULL},f[1]);
    close(f[1]);reader=f[0];fcntl(reader,F_SETFL,O_NONBLOCK);
    if(!worker){cancel_page();strcpy(problem,"Cannot start library");}
}
static void field(jsv v,const char *key,char *s,size_t size){
    jsv val;
    s[0]=0;
    if(js_member(v,key,&val))js_str(val,s,size);
}
static void poll_page(void){
    if(reader<0)return;
    ssize_t n=read(reader,response+received,sizeof response-1-received);
    if(n>0){received+=n;return;}
    if(n<0 && (errno==EAGAIN || errno==EINTR))return;
    cancel_page();dirty=1;
    response[received]=0;
    // A stale hit was already displayed. Replace only an untouched first
    // batch, never move a selection under the user's finger.
    jsv root=js_root(response,received),arr;
    int success=js_member(root,"rows",&arr);
    if(success)store_bytes('p',page_key,response,received);
    if(revalidating){
        revalidating=0;
        if(!success || !first_batch || indexrow>0 || drag || target_px || pending)return;
        discard(rows,nrows);rows=NULL;capacity=nrows=cursor=0;
    }
    consume_page();
}
static void reset_view(void){
    cancel_page();discard(rows,nrows);
    rows=NULL;capacity=nrows=cursor=total=scroll_px=target_px=0;
    order=requested_order=0;toast_until=0;
    more=1;drag=pending=0;held=highlight=-1;problem[0]=0;
}
static void open_tab(int t){
    reset_view();discard(saved.rows,saved.nrows);saved.rows=NULL;saved.nrows=0;
    browsing=1;tab=(t+3)%3;indexrow=0;collection[0]=0;fetch_more();
}
static void resume_list(void){
    if(!nrows){if(*collection){browsing=1;fetch_more();}else open_tab(tab);return;}
    browsing=1;drag=pending=0;held=-1;
}
static void back_page(void){
    if(*collection){
        reset_view();collection[0]=0;indexrow=saved_row;
        rows=saved.rows;nrows=saved.nrows;capacity=saved.capacity;
        cursor=saved.cursor;total=saved.total;more=saved.more;target_px=scroll_px=saved.scroll;
        saved.rows=NULL;saved.nrows=0;
    }else{browsing=0;cancel_page();}
}
static void select_row(void){
    if(cmd)return;
    char *uri=collection;
    if(indexrow>=0){
        if(indexrow>=nrows){fetch_more();return;}
        Row *row=&rows[indexrow];uri=row->uri;
        if(!*uri)return;
        if(!strncmp(uri,"spotify:album:",14) || !strncmp(uri,"spotify:playlist:",17)){
            parentrow=*row;
            strcpy(collection,uri);strcpy(heading,row->name);
            saved.rows=rows;saved.nrows=nrows;saved.capacity=capacity;saved.cursor=cursor;
            saved.total=total;saved.more=more;saved.scroll=target_px;saved_row=indexrow;
            rows=NULL;nrows=0;reset_view();indexrow=-1;fetch_more();return;
        }
    }
    if(!*uri)return;
    cancel_page();
    if(!mock)cmd=child((char*[]){"python3","library.py","play",uri,NULL},-1);
    browsing=0;focus=1;
}
static int max_scroll(void){return SDL_max(0,nrows-VISIBLE)*ROW_H;}
static void step_row(int delta){
    drag=pending=0;
    if(!nrows){if(delta>0 && *problem)fetch_more();return;}
    int want=indexrow+delta;
    if(want>=nrows && more){
        fetch_more();
        if(want>=nrows && indexrow==nrows-1 && more)pending=1;
    }
    indexrow=SDL_clamp(want,*collection?-1:0,nrows-1);
    if(indexrow*ROW_H<target_px+ROW_H)target_px=SDL_max(0,(indexrow-1)*ROW_H);
    if(indexrow*ROW_H>target_px+(VISIBLE-2)*ROW_H)target_px=SDL_min(max_scroll(),(indexrow-VISIBLE+2)*ROW_H);
    dirty=1;
}
static void scroll_tick(void){
    if(!browsing)return;
    if(requested_order!=order && !worker){
        if(*problem){
            requested_order=order;order_notice("Could not load all tracks");
        }else if(more)fetch_more();
        else if(!drag)apply_order();
    }
    if(pending && indexrow+1<nrows)step_row(1);
    if(!more || *problem)pending=0;
    if(held>=0 && NOW>=repeat_at){step_row(held==13?1:-1);repeat_at=NOW+105;}
    if(more && !*problem && target_px/ROW_H+16>=nrows)fetch_more();
}
static int touch_list(SDL_Event e){
    static int origin_x;
    if(e.type==SDL_MOUSEBUTTONDOWN && e.button.y<636){
        origin_x=e.button.x;
        held=-1;pending=0;drag=1;origin=e.button.y;anchor=scroll_px;
    }
    if(!drag || (e.type!=SDL_MOUSEMOTION && e.type!=SDL_MOUSEBUTTONUP))return 0;
    int dy=origin-(e.type==SDL_MOUSEMOTION?e.motion.y:e.button.y);
    int dx=(e.type==SDL_MOUSEMOTION?e.motion.x:e.button.x)-origin_x;
    // Lock the axis once the finger moves past tap jitter. Short drags
    // cancel taps even if they do not reach the tab-switch threshold.
    if(drag==1 && SDL_max(abs(dx),abs(dy))>12){
        if(abs(dx)>abs(dy))drag=3;
        else drag=origin>=152 && nrows?2:4;
    }
    if(drag>=3){
        if(e.type==SDL_MOUSEBUTTONUP){
            int sideways=drag==3 && abs(dx)>=56 && abs(dx)>abs(dy);
            drag=0;
            if(sideways && !*collection)open_tab(tab+(dx<0?1:-1));
        }
        return 1;
    }
    if(drag==2){
        scroll_px=target_px=SDL_clamp(anchor+dy,0,max_scroll());
        indexrow=SDL_clamp(indexrow,(scroll_px+ROW_H-1)/ROW_H,scroll_px/ROW_H+VISIBLE-1);
        highlight=153+indexrow*ROW_H-scroll_px;
        if(e.type==SDL_MOUSEBUTTONUP && dy>0 && scroll_px==max_scroll() && *problem)fetch_more();
        if(e.type==SDL_MOUSEBUTTONUP){target_px=(scroll_px+ROW_H/2)/ROW_H*ROW_H;drag=0;}
        return 1;
    }
    if(e.type==SDL_MOUSEBUTTONUP)drag=0;
    return 0;
}
static void browse_input(int b,int x,int y){
    if(b==1 || (*collection && y>=0 && y<76 && x<80)){back_page();return;}
    if(y>=0 && y<152){
        if(*collection){
            if(x>=590 && y>60){indexrow=-1;target_px=0;select_row();}
        }else if(y>=76)open_tab(x>=476?2:x>=250?1:0);
        return;
    }
    if(y>=152 && y<152+LIST_HEIGHT){
        int hit=(y-152+scroll_px)/ROW_H;
        if(hit<nrows){indexrow=hit;select_row();}
        else if(*problem)fetch_more();
        return;
    }
    if(!*collection){
        if(b==14 || b==4 || b==6)open_tab(tab-1);
        if(b==15 || b==5 || b==7)open_tab(tab+1);
    }
    if(b==12 || b==13)step_row(b==12?-1:1);
    if(b==0)select_row();
}
#include "listview.h"
