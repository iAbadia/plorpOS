/* Setup uses existence checks only. Credentials stay with Soloist and the library helper. */
static int setup;
static int key_ready(void){return mock || access("data/credentials/api_key",R_OK)==0;}
static int library_ready(void){return mock || access("library-auth.json",R_OK)==0;}
static int needs_pairing(void){
    if(mock || p.logged || !key_ready())return 0;
    FILE *f=fopen("run.log","r");
    if(!f)return 0;
    char line[512];int waiting=0;
    for(int i=0;i<120 && fgets(line,sizeof line,f);i++){
        if(strstr(line,"waiting for login"))waiting=1;
        if(strstr(line,"restoring session") || strstr(line,"logged in as"))waiting=0;
    }
    fclose(f);return waiting;
}
static void welcome(void){
    int key=key_ready(),linked=library_ready();
    box(0,0,720,720,0x0e141c);
    text(72,42,125,1,GREEN,"< Back");
    brand(360,44);
    text(360,124,660,3,WHITE,key && linked && p.logged?"Your player is set up":"Set up your player");
    text(360,172,665,1,DIM,key && linked && p.logged?"Choose music directly on your Rotate.":"Use the same Wi-Fi on the Rotate and computer.");
    const char *labels[]={"Playback key","Playback account","Your library"};
    const char *steps[]={key?"Saved on this Rotate":"Run Spotify Setup.cmd on your PC",
        p.logged?"Signed in on this Rotate":needs_pairing()?"Pair once from Spotify Devices":"Signing in automatically. Check Wi-Fi if slow.",
        linked?"Press A to open your library":"Approve access in Spotify Setup.cmd"};
    int ready[]={key,p.logged,linked};
    for(int i=0;i<3;i++){
        int y=215+i*113;
        box(40,y,640,100,0x192531);
        disc(91,y+50,21,ready[i]?GREEN:0xffbd78);
        if(ready[i]){
            color(0x101416);
            for(int j=-2;j<=2;j++){
                SDL_RenderDrawLine(r,81,y+49+j,88,y+56+j);
                SDL_RenderDrawLine(r,88,y+56+j,101,y+43+j);
            }
        }else text(91,y+50,40,1,0x101416,i==0?"1":i==1?"2":"3");
        text(383,y+32,515,1,WHITE,labels[i]);
        text(383,y+70,515,0,DIM,steps[i]);
    }
    text(360,578,664,0,DIM,"Setup needs SSH only while linking on your computer.");
    box(120,620,480,68,GREEN);
    text(360,654,450,1,0x091710,linked?"Open library":"Continue to player");
    SDL_RenderPresent(r);
}
static void welcome_action(void){
    setup=0;
    if(library_ready())open_tab(0);
}
