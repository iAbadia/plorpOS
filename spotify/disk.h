/* Disposable cache. Keep the directory open so a logout that
 * removes it also prevents this process from writing to a new login. */
#include <dirent.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
extern unsigned char *SHA256(const unsigned char *,size_t,unsigned char *);
enum { DISK_LIMIT=64*1024*1024, MAX_ENTRIES=1536, DAY=86400, FRESH=300 };
typedef struct {char name[67]; time_t created; size_t bytes;} Entry;
static Entry entries[MAX_ENTRIES];
static int disk=-1,nentries,page_hits,art_hits;
static size_t disk_bytes;
static void key_name(char *name,char kind,const char *key){
    unsigned char digest[32];
    SHA256((const unsigned char *)key,strlen(key),digest);
    name[0]=kind;
    for(int i=0;i<32;i++)sprintf(name+1+i*2,"%02x",digest[i]);
}
static void forget(int i){
    unlinkat(disk,entries[i].name,0);
    disk_bytes-=entries[i].bytes;
    entries[i]=entries[--nentries];
}
static void room(size_t bytes){
    while(nentries && (nentries>=MAX_ENTRIES || disk_bytes+bytes>DISK_LIMIT)){
        int oldest=0;
        for(int i=1;i<nentries;i++)if(entries[i].created<entries[oldest].created)oldest=i;
        forget(oldest);
    }
}
static int valid_age(char kind,time_t age){
    return age>=0 && age<(kind=='a'?7*DAY:DAY);
}
static void disk_open(void){
    if(mock || access("library-auth.json",R_OK))return;
    const char *path=access("cache-store",F_OK)==0?"cache-store/cache-v1":"cache-v1";
    if(mkdir(path,0700) && errno!=EEXIST)return;
    disk=open(path,O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
    if(disk<0)return;
    int copy=dup(disk);
    DIR *dir=fdopendir(copy);
    if(!dir){close(copy);close(disk);disk=-1;return;}
    struct dirent *d;
    time_t now=time(NULL);
    while((d=readdir(dir))){
        const char *name=d->d_name;
        if(!strncmp(name,".write-",7) && name[7] && strspn(name+7,"0123456789")==strlen(name+7)){
            struct stat temp;
            if(!fstatat(disk,name,&temp,AT_SYMLINK_NOFOLLOW) && now-temp.st_mtime>60)unlinkat(disk,name,0);
            continue;
        }
        if(strlen(name)!=65 || !strchr("ap",*name) || strspn(name+1,"0123456789abcdef")!=64)continue;
        struct stat st;
        if(fstatat(disk,name,&st,AT_SYMLINK_NOFOLLOW) || !S_ISREG(st.st_mode))continue;
        if(st.st_size<=32 || st.st_size>2097152+32 || !valid_age(*name,now-st.st_mtime)){
            unlinkat(disk,name,0);continue;
        }
        room(st.st_size);
        Entry *e=&entries[nentries++];
        memcpy(e->name,name,66);e->created=st.st_mtime;e->bytes=st.st_size;disk_bytes+=e->bytes;
    }
    closedir(dir);
}
static int lookup(const char *name){
    for(int i=0;i<nentries;i++)if(!strcmp(entries[i].name,name))return i;
    return -1;
}
static void store_bytes(char kind,const char *key,const void *data,size_t size){
    if(disk<0 || !size || size>2097152)return;
    struct statvfs fs;
    if(fstatvfs(disk,&fs) || (uint64_t)fs.f_bavail*fs.f_frsize<32*1024*1024)return;
    char name[67],tmp[48];
    key_name(name,kind,key);
    int prior=lookup(name);
    if(prior>=0)forget(prior);
    room(size+32);
    snprintf(tmp,sizeof tmp,".write-%ld",(long)getpid());
    int file=openat(disk,tmp,O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW|O_CLOEXEC,0600);
    if(file<0)return;
    unsigned char hash[32];
    SHA256(data,size,hash);
    int ok=write(file,hash,32)==32 && write(file,data,size)==(ssize_t)size;
    if(close(file) || !ok || renameat(disk,tmp,disk,name)){unlinkat(disk,tmp,0);return;}
    Entry *e=&entries[nentries++];
    strcpy(e->name,name);e->created=time(NULL);e->bytes=size+32;disk_bytes+=e->bytes;
}
static void *read_bytes(char kind,const char *key,size_t *size,int *stale){
    if(disk<0)return NULL;
    char name[67];key_name(name,kind,key);
    int i=lookup(name);
    if(i<0)return NULL;
    time_t age=time(NULL)-entries[i].created;
    if(!valid_age(kind,age)){forget(i);return NULL;}
    int file=openat(disk,name,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    if(file<0)return NULL;
    *size=entries[i].bytes-32;
    void *data=malloc(*size);
    unsigned char hash[32],check[32];
    int ok=data && read(file,hash,32)==32 && read(file,data,*size)==(ssize_t)*size &&
        !memcmp(hash,SHA256(data,*size,check),32);
    close(file);
    if(!ok){forget(i);free(data);return NULL;}
    if(stale)*stale=age>=FRESH;
    return data;
}
static SDL_Texture *disk_art(const char *url){
    size_t size;
    void *data=read_bytes('a',url,&size,NULL);
    if(!data)return NULL;
    SDL_Texture *t=IMG_LoadTexture_RW(r,SDL_RWFromConstMem(data,size),1);
    free(data);
    if(t)art_hits++;
    return t;
}
static void save_cover(const char *url){
    int file=open("cover.part",O_RDONLY|O_CLOEXEC);
    if(file<0)return;
    off_t n=lseek(file,0,SEEK_END);
    if(n>0 && n<=2097152){
        void *data=malloc(n);
        if(data && pread(file,data,n,0)==n)store_bytes('a',url,data,n);
        free(data);
    }
    close(file);
}
