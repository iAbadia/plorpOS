static int glide(int *current,int target){
    if(*current<0)*current=target;
    int diff=target-*current;
    if(abs(diff)<3)*current=target;
    else {*current+=diff*2/5;moving=1;}
    return *current;
}
static void arrow(int x,int y,int sign,int c){
    color(c);
    for(int i=-2;i<=2;i++){
        SDL_RenderDrawLine(r,x+sign*5+i,y,x-sign*5+i,y-10);
        SDL_RenderDrawLine(r,x+sign*5+i,y,x-sign*5+i,y+10);
    }
}
static void mini_player(void){
    rounded(15,636,690,76,12,0x243936);
    if(mock)tile("",26,644,56,1);
    else if(p.active && art && !strcmp(loaded,p.cover))cover_image(art,26,644,56);
    else tile("",26,644,56,0);
    left(98,659,440,1,WHITE,p.active && *p.title?p.title:cmd?"Starting playback...":"Now Playing");
    left(98,686,440,0,DIM,p.active && *p.artist?p.artist:"Open player");
    if(p.active){
        if(p.playing){box(575,659,7,27,WHITE);box(589,659,7,27,WHITE);}
        else tri(577,672,1,14,WHITE);
        box(623,656,1,32,0x576864);
    }
    color(WHITE);
    for(int i=-2;i<=2;i++){
        SDL_RenderDrawLine(r,651,678+i,663,666+i);
        SDL_RenderDrawLine(r,663,666+i,675,678+i);
    }
    box(28,708,664,3,0x576864);
    if(p.duration>0)box(28,708,664*player_position(&p,NOW)/p.duration,3,GREEN);
}
static void draw_page(void){
    int inside=!!*collection;
    static int pill=-1;
    box(0,0,720,720,0x121212);
    if(inside){
        arrow(44,43,-1,WHITE);
        tile(parentrow.cover,81,16,112,saved_row);
        left(216,38,287,0,DIM,tab==2?"Album":order?orders[order]:"Playlist");
        left(216,75,383,2,WHITE,heading);
        left(216,111,377,0,DIM,parentrow.by);
        brand(608,33);
        if(indexrow<0){disc(643,103,37,WHITE);disc(643,103,34,0x121212);}
        disc(643,103,30,GREEN);tri(636,103,1,14,0x101010);
    }else{
        left(26,42,480,3,WHITE,"Your Library");
        brand(607,42);
        int x=glide(&pill,24+tab*226);
        for(int i=0;i<3;i++)rounded(24+i*226,86,212,49,24,0x282828);
        rounded(x,86,212,49,24,GREEN);
        for(int i=0;i<3;i++)text(130+i*226,110,204,1,
            abs(x-24-i*226)<90?0x101010:WHITE,tabs[i]);
    }
    glide(&scroll_px,target_px);
    SDL_RenderSetClipRect(r,&(SDL_Rect){0,152,720,LIST_HEIGHT});
    if(indexrow>=0 && nrows)rounded(16,glide(&highlight,153+indexrow*ROW_H-target_px),688,ROW_H-2,11,0x303030);
    else highlight=-1;
    for(int i=scroll_px/ROW_H;i<nrows && i*ROW_H<scroll_px+LIST_HEIGHT;i++){
        int y=152+i*ROW_H-scroll_px;
        Row *row=rows+i;
        int active=p.active && *row->uri && !strcmp(row->uri,p.uri);
        int tracks=inside || tab==1;
        if(inside && tab==2){
            char num[16];snprintf(num,sizeof num,"%d",row->number);
            text(65,y+34,68,1,active?GREEN:DIM,num);
        }else tile(row->cover,34,y+6,56,i);
        int width=active?450:465;
        left(116,y+(*row->by?20:34),width,1,active?GREEN:*row->uri?WHITE:DIM,row->name);
        int start=116;
        if(row->rated){
            rounded(start,y+39,21,20,3,DIM);
            text(start+11,y+49,19,0,0x101010,"E");start+=30;
        }
        left(start,y+49,width+116-start,0,DIM,row->by);
        if(row->duration>0)stamp(644,y+34,row->duration);
        if(active){
            for(int j=0;j<3;j++)box(582+j*7,y+44-(j==1?23:14),4,j==1?23:14,GREEN);
        }else if(!tracks)arrow(649,y+34,1,DIM);
    }
    SDL_RenderSetClipRect(r,NULL);
    if(nrows>VISIBLE){
        int length=SDL_max(total,nrows);
        int height=SDL_max(24,LIST_HEIGHT*VISIBLE/length);
        int top=(LIST_HEIGHT-height)*scroll_px/((length-VISIBLE)*ROW_H);
        rounded(709,152+top,5,height,2,0x828282);
    }
    if(!nrows){
        if(worker){
            moving=1;
            box(260,360,200,4,0x333333);
            box(335+73*SDL_sin(NOW*.005),360,50,4,GREEN);
        }
        text(360,408,675,1,DIM,worker?"Loading...":*problem?problem:"No items here");
    }
    mini_player();
    if(playlist() && (requested_order!=order || NOW<toast_until)){
        char message[128];
        if(requested_order!=order)snprintf(message,sizeof message,"Order: %s  (%d loaded)",orders[requested_order],nrows);
        else if(toast==orders[order])snprintf(message,sizeof message,"Order: %s",toast);
        else snprintf(message,sizeof message,"%s",toast);
        rounded(113,560,494,55,27,WHITE);
        text(360,587,468,1,0x121212,message);
    }
}
