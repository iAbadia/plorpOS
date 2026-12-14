#include "disk.h"
/* Two downloads at a time. Unlinked files keep the bytes private until decode. */
typedef struct {
    char url[1024];
    SDL_Texture *tex;
    int handle;
    pid_t pid;
    int64_t touched;
} Thumb;
static Thumb cache[20];
static SDL_Texture *logo;
static int moving;
static void rounded(int x,int y,int w,int h,int radius,int c){
    box(x,y+radius,w,h-2*radius,c);
    for(int i=0;i<radius;i++){
        int pad=radius-(int)SDL_sqrt(radius*radius-(radius-i-1)*(radius-i-1));
        box(x+pad,y+i,w-2*pad,1,c);box(x+pad,y+h-1-i,w-2*pad,1,c);
    }
}
static void brand(int x,int y){
    if(logo)SDL_RenderCopy(r,logo,NULL,&(SDL_Rect){x-73,y-20,146,40});
    else text(x,y,190,1,WHITE,"Spotify");
}
static void cover_image(SDL_Texture *t,int x,int y,int side){
    int w,h;
    if(!t || SDL_QueryTexture(t,NULL,NULL,&w,&h) || w<=0 || h<=0)return;
    int longside=w>h?w:h;
    w=w*side/longside;h=h*side/longside;
    x+=(side-w)/2;y+=(side-h)/2;
    SDL_Rect dest={x,y,w,h};
    if(h<10 || w<10){SDL_RenderCopy(r,t,NULL,&dest);return;}
    SDL_Rect prior;
    int clipped=SDL_RenderIsClipEnabled(r);
    SDL_RenderGetClipRect(r,&prior);
    for(int i=0;i<7;i++){
        int inset=(int[]){3,1,1,0,1,1,3}[i];
        int line=i<3?i:i==3?3:h-7+i;
        SDL_Rect clip={x+inset,y+line,w-2*inset,i==3?h-6:1};
        if(clipped && !SDL_IntersectRect(&prior,&clip,&clip))continue;
        SDL_RenderSetClipRect(r,&clip);
        SDL_RenderCopy(r,t,NULL,&dest);
    }
    SDL_RenderSetClipRect(r,clipped?&prior:NULL);
}
static void poll_covers(void){
    for(int i=0;i<20;i++){
        Thumb *t=cache+i;int status;
        if(!t->pid || waitpid(t->pid,&status,WNOHANG)<=0)continue;
        t->pid=0;
        off_t size=lseek(t->handle,0,SEEK_END);
        if(!status && size>0 && size<=2097152){
            void *bytes=malloc(size);
            if(bytes && pread(t->handle,bytes,size,0)==size)
                t->tex=IMG_LoadTexture_RW(r,SDL_RWFromConstMem(bytes,size),1);
            if(t->tex)store_bytes('a',t->url,bytes,size);
            free(bytes);
        }
        close(t->handle);dirty=1;
    }
}
static SDL_Texture *thumbnail(const char *url){
    if(!*url || mock)return NULL;
    int busy=0;Thumb *old=NULL;
    for(int i=0;i<20;i++){
        Thumb *t=cache+i;
        if(!strcmp(url,t->url)){
            if(!t->tex && !t->pid && NOW-t->touched>30000)t->url[0]=0;
            else {if(t->tex)t->touched=NOW;return t->tex;}
        }
        if(t->pid)busy++;
        else if(!old || t->touched<old->touched)old=t;
    }
    if(!old)return NULL;
    SDL_Texture *hit=disk_art(url);
    if(hit){
        SDL_DestroyTexture(old->tex);
        *old=(Thumb){.tex=hit,.touched=NOW};
        SDL_strlcpy(old->url,url,sizeof old->url);
        return hit;
    }
    if(busy>=2)return NULL;
    char name[]="/tmp/rg-thumb-XXXXXX";
    int file=mkostemp(name,O_CLOEXEC);
    if(file<0)return NULL;
    unlink(name);
    SDL_DestroyTexture(old->tex);
    *old=(Thumb){.handle=file,.touched=NOW};
    SDL_strlcpy(old->url,url,sizeof old->url);
    old->pid=child((char*[]){"curl","-q","-fs","--proto","=https","--max-time","6","--max-filesize","2097152",(char*)url,NULL},file);
    if(!old->pid)close(file);
    return NULL;
}
static void close_covers(void){
    for(int i=0;i<20;i++){
        Thumb *t=cache+i;
        if(t->pid){stopchild(&t->pid);close(t->handle);}
        SDL_DestroyTexture(t->tex);
    }
    SDL_DestroyTexture(logo);
}
static void tile(const char *url,int x,int y,int n,int i){
    SDL_Texture *t=thumbnail(url);
    if(t){cover_image(t,x,y,n);return;}
    if(mock){
        int bg[]={0x403457,0xc24532,0x154738,0x325388,0x542136,0xe6b867};
        int fg[]={0xffac73,0xffde95,0xaee7c4,0x9bcfff,0xff91a1,0x292619};
        i%=6;rounded(x,y,n,n,4,bg[i]);
        if(i%3==0){
            disc(x+n/2,y+n*2/5,n/4,fg[i]);
            for(int j=0;j<5;j++)box(x+2,y+n/2+j*n/14,n-4,2,bg[i]);
            for(int j=0;j<3;j++)box(x+n/6,y+n*3/4+j*n/16,2*n/3,1,fg[i]);
        }else if(i%3==1){
            for(int j=0;j<5;j++)tri(x+n/6+j*n/8,y+n/2,1,n/5,fg[i]);
        }else for(int j=4;j>0;j--)disc(x+n/2,y+n/2,j*n/10,j%2?bg[i]:fg[i]);
    }else{
        rounded(x,y,n,n,4,0x292929);
        int a=x+n/2,b=y+n/2;
        disc(a-7,b+10,6,DIM);box(a-4,b-14,4,24,DIM);box(a,b-14,13,5,DIM);
    }
}
