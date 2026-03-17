#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <malloc.h>
#include <switch.h>
#include "font8x8.h"

#define SCREEN_W 1280
#define SCREEN_H 720
#define COLOR_WHITE  0xFFFFFFFF
#define COLOR_BLACK  0xFF000000
#define COLOR_BLUE   0xFFFF0000
#define COLOR_RED    0xFF0000FF
#define COLOR_GRAY   0xFF888888
#define COLOR_YELLOW 0xFF00FFFF
#define MAX_PUNTOS 10

#define PADDLE_W 20
#define PADDLE_H 200
#define PADDLE_SPEED 8
#define STICK_DEAD 20000
#define BALL_SIZE 20
#define BALL_SPEED_INICIAL 6
#define BALL_SPEED_MAX 16

#define SAMPLE_RATE 48000
#define MAX_SAMPLES 48000
#define MAX_CONFETI 200

#define CONFIRMAR(k) ((k) & (HidNpadButton_A | HidNpadButton_L | HidNpadButton_R))
#define ARRIBA(k) ((k) & HidNpadButton_Up)
#define ABAJO(k)  ((k) & HidNpadButton_Down)

typedef enum { INTRO, PANTALLA_INICIO, SEL_MODO, SEL_DIFICULTAD, CONTEO, JUGANDO, PAUSADO, VICTORIA } Estado;
typedef enum { MODO_2P, MODO_CPU } Modo;
typedef enum { DIFICULTAD_FACIL, DIFICULTAD_MEDIO, DIFICULTAD_DIFICIL } Dificultad;

typedef struct { float x, y, vy, vx; u32 color; int activo; int size; } Particula;
static Particula confeti[MAX_CONFETI];

void iniciarConfeti() {
    u32 colores[] = { 0xFF00FFFF, 0xFF0000FF, 0xFFFF0000, 0xFF00FF00, 0xFFFF00FF, 0xFFFFFF00 };
    for (int i = 0; i < MAX_CONFETI; i++) {
        confeti[i].x = rand() % SCREEN_W;
        confeti[i].y = -(rand() % SCREEN_H);
        confeti[i].vy = 2.0f + (rand() % 4);
        confeti[i].vx = -1.5f + (float)(rand() % 30) / 10.0f;
        confeti[i].color = colores[rand() % 6];
        confeti[i].activo = 1;
        confeti[i].size = 4 + rand() % 6;
    }
}

void actualizarConfeti() {
    for (int i = 0; i < MAX_CONFETI; i++) {
        if (!confeti[i].activo) continue;
        confeti[i].y += confeti[i].vy;
        confeti[i].x += confeti[i].vx;
        if (confeti[i].y > SCREEN_H) { confeti[i].y = -(rand() % 100); confeti[i].x = rand() % SCREEN_W; }
    }
}

void dibujarConfeti(u32* fb) {
    for (int i = 0; i < MAX_CONFETI; i++) {
        if (!confeti[i].activo) continue;
        int x=(int)confeti[i].x, y=(int)confeti[i].y, s=confeti[i].size;
        for (int py=y; py<y+s && py<SCREEN_H; py++)
            for (int px=x; px<x+s && px<SCREEN_W; px++)
                if (px>=0 && py>=0) fb[py*SCREEN_W+px]=confeti[i].color;
    }
}

static AudioDriver drv;
static AudioDriverWaveBuf wbuf[2];
static s16* audioBuffer = NULL;
static int audioBufIdx = 0;
static bool audioInited = false;

static const float notasVictoria[] = {
    523.25f,659.25f,783.99f,1046.5f,783.99f,1046.5f,1318.5f,
    1046.5f,783.99f,659.25f,523.25f,659.25f,783.99f,1046.5f
};
static const int dursVictoria[] = { 80,80,80,200,80,80,300,80,80,80,80,80,80,400 };
static const int totalNotasVictoria = 14;

static const float notasMenu[] = {
    523.25f,659.25f,783.99f,659.25f,523.25f,440.0f,523.25f,0.0f,
    659.25f,783.99f,880.0f,783.99f,659.25f,523.25f,659.25f,0.0f
};
static const int dursMenu[] = { 120,120,120,120,120,120,240,120,120,120,120,120,120,120,240,180 };
static const int totalNotasMenu = 16;

static int notaActual=0, notaTimer=0;
static bool tocandoVictoria=false, tocandoMenu=false;

void initAudio() {
    static const AudioRendererConfig arConfig = {
        .output_rate=AudioRendererOutputRate_48kHz,
        .num_voices=24,.num_effects=0,.num_sinks=1,.num_mix_objs=1,.num_mix_buffers=2,
    };
    if (R_FAILED(audrenInitialize(&arConfig))) return;
    if (R_FAILED(audrvCreate(&drv,&arConfig,2))) { audrenExit(); return; }
    int memPoolSize=(MAX_SAMPLES*2*sizeof(s16)+AUDREN_MEMPOOL_ALIGNMENT-1)&~(AUDREN_MEMPOOL_ALIGNMENT-1);
    audioBuffer=(s16*)memalign(AUDREN_MEMPOOL_ALIGNMENT,memPoolSize);
    if (!audioBuffer) { audrvClose(&drv); audrenExit(); return; }
    memset(audioBuffer,0,memPoolSize);
    int mpid=audrvMemPoolAdd(&drv,audioBuffer,memPoolSize);
    audrvMemPoolAttach(&drv,mpid);
    static const u8 sinkChannels[]={0,1};
    audrvDeviceSinkAdd(&drv,AUDREN_DEFAULT_DEVICE_NAME,2,sinkChannels);
    audrvUpdate(&drv);
    audrenStartAudioRenderer();
    audrvVoiceInit(&drv,0,1,PcmFormat_Int16,SAMPLE_RATE);
    audrvVoiceSetDestinationMix(&drv,0,AUDREN_FINAL_MIX_ID);
    audrvVoiceSetMixFactor(&drv,0,1.0f,0,0);
    audrvVoiceSetMixFactor(&drv,0,1.0f,0,1);
    audioInited=true;
}

void playBeep(int freq, int durationMs, float vol) {
    if (!audioInited) return;
    int samples=SAMPLE_RATE*durationMs/1000;
    if (samples>MAX_SAMPLES) samples=MAX_SAMPLES;
    s16* buf=&audioBuffer[audioBufIdx*MAX_SAMPLES];
    for (int i=0; i<samples; i++) {
        float t=(float)i/SAMPLE_RATE;
        float fade=1.0f-(float)i/samples;
        float wave=sinf(2.0f*M_PI*freq*t)>0?1.0f:-1.0f;
        buf[i]=freq>0?(s16)(wave*fade*vol*32767.0f):0;
    }
    armDCacheFlush(buf,samples*sizeof(s16));
    memset(&wbuf[audioBufIdx],0,sizeof(AudioDriverWaveBuf));
    wbuf[audioBufIdx].data_raw=buf;
    wbuf[audioBufIdx].size=samples*sizeof(s16);
    wbuf[audioBufIdx].start_sample_offset=0;
    wbuf[audioBufIdx].end_sample_offset=samples;
    wbuf[audioBufIdx].is_looping=false;
    audrvVoiceStop(&drv,0);
    audrvVoiceAddWaveBuf(&drv,0,&wbuf[audioBufIdx]);
    audrvVoiceStart(&drv,0);
    audrvUpdate(&drv);
    audioBufIdx=1-audioBufIdx;
}

void iniciarVictoria() {
    notaActual=0; notaTimer=0; tocandoVictoria=true; tocandoMenu=false;
    playBeep((int)notasVictoria[0],dursVictoria[0],0.4f);
    notaTimer=dursVictoria[0];
}

void iniciarMenu() {
    notaActual=0; notaTimer=0; tocandoMenu=true; tocandoVictoria=false;
    if (notasMenu[0]>0) playBeep((int)notasMenu[0],dursMenu[0],0.2f);
    notaTimer=dursMenu[0];
}

void detenerMusica() { tocandoMenu=false; tocandoVictoria=false; }

void actualizarMusica() {
    if (tocandoVictoria) {
        if (--notaTimer<=0) {
            if (++notaActual>=totalNotasVictoria) { tocandoVictoria=false; return; }
            playBeep((int)notasVictoria[notaActual],dursVictoria[notaActual],0.4f);
            notaTimer=dursVictoria[notaActual];
        }
    } else if (tocandoMenu) {
        if (--notaTimer<=0) {
            notaActual=(notaActual+1)%totalNotasMenu;
            if (notasMenu[notaActual]>0) playBeep((int)notasMenu[notaActual],dursMenu[notaActual],0.2f);
            notaTimer=dursMenu[notaActual];
        }
    }
}

void exitAudio() {
    if (!audioInited) return;
    audrvClose(&drv); audrenExit(); free(audioBuffer);
}

void drawPixel(u32* fb, int x, int y, u32 color) {
    if (x>=0&&x<SCREEN_W&&y>=0&&y<SCREEN_H) fb[y*SCREEN_W+x]=color;
}
void drawRect(u32* fb, int x, int y, int w, int h, u32 color) {
    for (int py=y;py<y+h;py++) for (int px=x;px<x+w;px++) drawPixel(fb,px,py,color);
}
void drawLine(u32* fb, int x, u32 color) {
    for (int y=0;y<SCREEN_H;y+=20) drawRect(fb,x,y,4,10,color);
}
void drawChar(u32* fb, char c, int x, int y, int scale, u32 color) {
    if (c<0||c>127) return;
    for (int row=0;row<8;row++)
        for (int col=0;col<8;col++)
            if (font8x8_basic[(int)c][row]&(1<<col))
                drawRect(fb,x+col*scale,y+row*scale,scale,scale,color);
}
void drawText(u32* fb, const char* str, int x, int y, int scale, u32 color) {
    for (int i=0;str[i];i++) drawChar(fb,str[i],x+i*8*scale+i*scale,y,scale,color);
}
void drawTextCentered(u32* fb, const char* str, int cx, int y, int scale, u32 color) {
    int len=strlen(str);
    int totalW=len*8*scale+(len-1)*scale;
    drawText(fb,str,cx-totalW/2,y,scale,color);
}
void drawNumberCentered(u32* fb, int num, int cx, int y, int scale, u32 color) {
    char buf[8];
    if (num>=10){buf[0]='0'+num/10;buf[1]='0'+num%10;buf[2]=0;}
    else{buf[0]='0'+num;buf[1]=0;}
    drawTextCentered(fb,buf,cx,y,scale,color);
}

void flashPantalla(u32* fb, u32 color, int intensidad) {
    for (int y=0;y<SCREEN_H;y++)
        for (int x=0;x<SCREEN_W;x++) {
            u32 px=fb[y*SCREEN_W+x];
            u8 r=(px>>0)&0xFF,g=(px>>8)&0xFF,b=(px>>16)&0xFF;
            u8 fr=(color>>0)&0xFF,fg=(color>>8)&0xFF,fb2=(color>>16)&0xFF;
            r=r+(fr-r)*intensidad/10; g=g+(fg-g)*intensidad/10; b=b+(fb2-b)*intensidad/10;
            fb[y*SCREEN_W+x]=0xFF000000|(b<<16)|(g<<8)|r;
        }
}

u32 colorPelota(int velocidad) {
    float t=(float)(velocidad-BALL_SPEED_INICIAL)/(BALL_SPEED_MAX-BALL_SPEED_INICIAL);
    if (t>1.0f) t=1.0f; if (t<0.0f) t=0.0f;
    u8 b=(u8)(255*(1.0f-t));
    return 0xFF000000|(b<<16)|(0xFF<<8)|0xFF;
}

void resetPelota(int *bx,int *by,int *bdx,int *bdy,int *vel,int dir) {
    *bx=dir>0?SCREEN_W/4:SCREEN_W*3/4;
    *by=SCREEN_H/2-BALL_SIZE/2;
    *vel=BALL_SPEED_INICIAL;
    *bdx=dir*BALL_SPEED_INICIAL;
    *bdy=BALL_SPEED_INICIAL;
}

void actualizarCPU(int *p2y,int by,int bdy,int bdx,Dificultad dif) {
    int velocidadCPU,error;
    switch(dif){
        case DIFICULTAD_FACIL:   velocidadCPU=4; error=25; break;
        case DIFICULTAD_MEDIO:   velocidadCPU=6; error=12; break;
        case DIFICULTAD_DIFICIL: default: velocidadCPU=8; error=4; break;
    }
    if (bdx>0) {
        int objetivo=by-PADDLE_H/2+BALL_SIZE/2;
        int centro=*p2y+PADDLE_H/2;
        if (centro<objetivo-error) *p2y+=velocidadCPU;
        else if (centro>objetivo+error) *p2y-=velocidadCPU;
    }
    if (*p2y<0) *p2y=0;
    if (*p2y>SCREEN_H-PADDLE_H) *p2y=SCREEN_H-PADDLE_H;
}

// Mueve paleta — funciona vertical (eje Y) y horizontal (eje X)
void moverPaleta(int *py, HidAnalogStickState stick, u64 k) {
    // Vertical normal
    if (stick.y < -STICK_DEAD || k & HidNpadButton_Down) *py += PADDLE_SPEED;
    if (stick.y >  STICK_DEAD || k & HidNpadButton_Up)   *py -= PADDLE_SPEED;
    // Horizontal (Joy-Con de lado) — eje X invertido
    if (stick.x < -STICK_DEAD) *py += PADDLE_SPEED;
    if (stick.x >  STICK_DEAD) *py -= PADDLE_SPEED;
    if (*py<0) *py=0;
    if (*py>SCREEN_H-PADDLE_H) *py=SCREEN_H-PADDLE_H;
}

int main(int argc, char* argv[]) {
    srand(svcGetSystemTick());
    initAudio();

    padConfigureInput(2, HidNpadStyleSet_NpadStandard);
    PadState pad1,pad2;
    padInitialize(&pad1,HidNpadIdType_No1);
    padInitialize(&pad2,HidNpadIdType_No2);

    NWindow* win=nwindowGetDefault();
    Framebuffer fb;
    framebufferCreate(&fb,win,SCREEN_W,SCREEN_H,PIXEL_FORMAT_RGBA_8888,2);
    framebufferMakeLinear(&fb);

    int p1y=SCREEN_H/2-PADDLE_H/2;
    int p2y=SCREEN_H/2-PADDLE_H/2;
    int bx,by,bdx,bdy,velocidad;
    resetPelota(&bx,&by,&bdx,&bdy,&velocidad,-1);

    int score1=0,score2=0,ganador=0;
    Estado estado=INTRO;
    Modo modo=MODO_2P;
    Dificultad dificultad=DIFICULTAD_MEDIO;
    int parpadeo=0,selMenu=0;

    int introTimer=180,introOffset=SCREEN_W;
    bool menuMusicaIniciada=false;
    int conteoTimer=0,conteoNum=3;
    int flashTimer=0;
    u32 flashColor=COLOR_WHITE;
    bool desdePausa=false;

    while (appletMainLoop()) {
        padUpdate(&pad1);
        padUpdate(&pad2);
        u64 kDown1=padGetButtonsDown(&pad1);
        u64 kDown2=padGetButtonsDown(&pad2);
        u64 k1=padGetButtons(&pad1);
        u64 k2=padGetButtons(&pad2);

        parpadeo=(parpadeo+1)%60;
        actualizarMusica();

        u32* framebuf=(u32*)framebufferBegin(&fb,NULL);
        memset(framebuf,0,SCREEN_W*SCREEN_H*sizeof(u32));

        if (estado==INTRO) {
            introTimer--;
            if (introOffset>0) introOffset-=18;
            if (introOffset<0) introOffset=0;
            if (introOffset==0&&!menuMusicaIniciada){iniciarMenu();menuMusicaIniciada=true;}
            drawLine(framebuf,SCREEN_W/2,COLOR_GRAY);
            drawTextCentered(framebuf,"PONG",  SCREEN_W/2-introOffset,SCREEN_H/2-100,10,COLOR_BLUE);
            drawTextCentered(framebuf,"SWITCH",SCREEN_W/2+introOffset,SCREEN_H/2+20, 8, COLOR_RED);
            if (introTimer<=0) estado=PANTALLA_INICIO;
            if (CONFIRMAR(kDown1)||CONFIRMAR(kDown2)) {
                if (!menuMusicaIniciada){iniciarMenu();menuMusicaIniciada=true;}
                estado=PANTALLA_INICIO;
            }

        } else if (estado==PANTALLA_INICIO) {
            if (!menuMusicaIniciada){iniciarMenu();menuMusicaIniciada=true;}
            drawRect(framebuf,40,SCREEN_H/2-PADDLE_H/2,PADDLE_W,PADDLE_H,COLOR_BLUE);
            drawRect(framebuf,SCREEN_W-60,SCREEN_H/2-PADDLE_H/2,PADDLE_W,PADDLE_H,COLOR_RED);
            drawLine(framebuf,SCREEN_W/2,COLOR_WHITE);
            drawTextCentered(framebuf,"PONG",  SCREEN_W/2,160,10,COLOR_BLUE);
            drawTextCentered(framebuf,"SWITCH",SCREEN_W/2,280, 8,COLOR_RED);
            if (parpadeo<40)
                drawTextCentered(framebuf,"PRESIONA A PARA INICIAR",SCREEN_W/2,500,3,COLOR_WHITE);
            if (kDown1&HidNpadButton_Plus) break;
            if (CONFIRMAR(kDown1)||CONFIRMAR(kDown2)){estado=SEL_MODO;selMenu=0;desdePausa=false;}

        } else if (estado==SEL_MODO) {
            drawTextCentered(framebuf,"SELECCIONA MODO",SCREEN_W/2,180,4,COLOR_WHITE);
            u32 c1=selMenu==0?COLOR_YELLOW:COLOR_GRAY;
            u32 c2=selMenu==1?COLOR_YELLOW:COLOR_GRAY;
            drawTextCentered(framebuf,"2 JUGADORES",SCREEN_W/2,300,4,c1);
            drawTextCentered(framebuf,"VS CPU",     SCREEN_W/2,420,4,c2);
            if (selMenu==0) drawTextCentered(framebuf,">",SCREEN_W/2-180,300,4,COLOR_YELLOW);
            else            drawTextCentered(framebuf,">",SCREEN_W/2-120,420,4,COLOR_YELLOW);
            drawTextCentered(framebuf,"ARRIBA/ABAJO PARA MOVER",SCREEN_W/2,580,2,COLOR_GRAY);
            drawTextCentered(framebuf,"A / L / R PARA CONFIRMAR",SCREEN_W/2,610,2,COLOR_GRAY);

            // Solo kDown para evitar drift
            if (ARRIBA(kDown1)||ARRIBA(kDown2)) { if(selMenu>0) selMenu--; }
            if (ABAJO(kDown1) ||ABAJO(kDown2))  { if(selMenu<1) selMenu++; }

            if (CONFIRMAR(kDown1)||CONFIRMAR(kDown2)) {
                modo=selMenu==0?MODO_2P:MODO_CPU;
                if (modo==MODO_CPU){estado=SEL_DIFICULTAD;selMenu=1;}
                else {
                    detenerMusica();
                    estado=CONTEO;conteoNum=3;conteoTimer=60;
                    if (!desdePausa){score1=0;score2=0;p1y=SCREEN_H/2-PADDLE_H/2;p2y=SCREEN_H/2-PADDLE_H/2;}
                    resetPelota(&bx,&by,&bdx,&bdy,&velocidad,-1);
                    playBeep(600,100,0.3f);
                }
            }
            if (kDown1&HidNpadButton_B||kDown2&HidNpadButton_B) {
                if (desdePausa) estado=PAUSADO;
                else estado=PANTALLA_INICIO;
            }

        } else if (estado==SEL_DIFICULTAD) {
            drawTextCentered(framebuf,"DIFICULTAD",SCREEN_W/2,150,4,COLOR_WHITE);
            u32 cf=selMenu==0?COLOR_YELLOW:COLOR_GRAY;
            u32 cm=selMenu==1?COLOR_YELLOW:COLOR_GRAY;
            u32 cd=selMenu==2?COLOR_YELLOW:COLOR_GRAY;
            drawTextCentered(framebuf,"FACIL",  SCREEN_W/2,270,4,cf);
            drawTextCentered(framebuf,"MEDIO",  SCREEN_W/2,380,4,cm);
            drawTextCentered(framebuf,"DIFICIL",SCREEN_W/2,490,4,cd);
            if (selMenu==0) drawTextCentered(framebuf,">",SCREEN_W/2-120,270,4,COLOR_YELLOW);
            else if(selMenu==1) drawTextCentered(framebuf,">",SCREEN_W/2-120,380,4,COLOR_YELLOW);
            else drawTextCentered(framebuf,">",SCREEN_W/2-140,490,4,COLOR_YELLOW);
            drawTextCentered(framebuf,"ARRIBA/ABAJO PARA MOVER",SCREEN_W/2,600,2,COLOR_GRAY);

            if (ARRIBA(kDown1)||ARRIBA(kDown2)){if(selMenu>0)selMenu--;}
            if (ABAJO(kDown1) ||ABAJO(kDown2)) {if(selMenu<2)selMenu++;}

            if (CONFIRMAR(kDown1)||CONFIRMAR(kDown2)) {
                dificultad=selMenu;
                detenerMusica();
                estado=CONTEO;conteoNum=3;conteoTimer=60;
                if (!desdePausa){score1=0;score2=0;p1y=SCREEN_H/2-PADDLE_H/2;p2y=SCREEN_H/2-PADDLE_H/2;}
                resetPelota(&bx,&by,&bdx,&bdy,&velocidad,-1);
                playBeep(600,100,0.3f);
            }
            if (kDown1&HidNpadButton_B||kDown2&HidNpadButton_B){estado=SEL_MODO;selMenu=modo==MODO_CPU?1:0;}

        } else if (estado==CONTEO) {
            drawLine(framebuf,SCREEN_W/2,COLOR_GRAY);
            drawRect(framebuf,40,p1y,PADDLE_W,PADDLE_H,COLOR_BLUE);
            drawRect(framebuf,SCREEN_W-60,p2y,PADDLE_W,PADDLE_H,COLOR_RED);
            drawNumberCentered(framebuf,score1,SCREEN_W/2-100,20,6,COLOR_BLUE);
            drawNumberCentered(framebuf,score2,SCREEN_W/2+100,20,6,COLOR_RED);
            if (--conteoTimer<=0) {
                if (--conteoNum<=0){estado=JUGANDO;playBeep(800,150,0.5f);}
                else{conteoTimer=60;playBeep(600,100,0.3f);}
            }
            if (conteoNum>0) {
                char num[4];num[0]='0'+conteoNum;num[1]=0;
                drawTextCentered(framebuf,num,SCREEN_W/2,SCREEN_H/2-60,12,COLOR_WHITE);
            } else {
                drawTextCentered(framebuf,"GO!",SCREEN_W/2,SCREEN_H/2-60,10,COLOR_YELLOW);
            }

        } else if (estado==PAUSADO) {
            drawLine(framebuf,SCREEN_W/2,COLOR_GRAY);
            drawRect(framebuf,40,p1y,PADDLE_W,PADDLE_H,COLOR_BLUE);
            drawRect(framebuf,SCREEN_W-60,p2y,PADDLE_W,PADDLE_H,COLOR_RED);
            drawNumberCentered(framebuf,score1,SCREEN_W/2-100,20,6,COLOR_BLUE);
            drawNumberCentered(framebuf,score2,SCREEN_W/2+100,20,6,COLOR_RED);
            drawTextCentered(framebuf,"PAUSA",SCREEN_W/2,220,7,COLOR_WHITE);
            u32 c0=selMenu==0?COLOR_YELLOW:COLOR_WHITE;
            u32 c1=selMenu==1?COLOR_YELLOW:COLOR_WHITE;
            u32 c2=selMenu==2?COLOR_YELLOW:COLOR_WHITE;
            drawTextCentered(framebuf,"REANUDAR",    SCREEN_W/2,360,3,c0);
            drawTextCentered(framebuf,"CAMBIAR MODO",SCREEN_W/2,410,3,c1);
            drawTextCentered(framebuf,"MENU",        SCREEN_W/2,460,3,c2);
            if (selMenu==0) drawTextCentered(framebuf,">",SCREEN_W/2-130,360,3,COLOR_YELLOW);
            else if(selMenu==1) drawTextCentered(framebuf,">",SCREEN_W/2-180,410,3,COLOR_YELLOW);
            else drawTextCentered(framebuf,">",SCREEN_W/2-90,460,3,COLOR_YELLOW);

            if (ARRIBA(kDown1)||ARRIBA(kDown2)){if(selMenu>0)selMenu--;}
            if (ABAJO(kDown1) ||ABAJO(kDown2)) {if(selMenu<2)selMenu++;}

            if (CONFIRMAR(kDown1)||CONFIRMAR(kDown2)) {
                if (selMenu==0){estado=JUGANDO;selMenu=0;}
                else if(selMenu==1){desdePausa=true;estado=SEL_MODO;selMenu=modo==MODO_CPU?1:0;}
                else{menuMusicaIniciada=false;estado=PANTALLA_INICIO;selMenu=0;}
            }
            if (kDown1&HidNpadButton_B||kDown2&HidNpadButton_B){estado=JUGANDO;selMenu=0;}

        } else if (estado==VICTORIA) {
            u32 colorGan=ganador==1?COLOR_BLUE:COLOR_RED;
            actualizarConfeti();
            dibujarConfeti(framebuf);
            drawNumberCentered(framebuf,score1,SCREEN_W/2-100,20,6,COLOR_BLUE);
            drawNumberCentered(framebuf,score2,SCREEN_W/2+100,20,6,COLOR_RED);
            if (ganador==1)
                drawTextCentered(framebuf,"GANA JUGADOR 1!",SCREEN_W/2,260,5,colorGan);
            else if(modo==MODO_CPU)
                drawTextCentered(framebuf,"GANA LA CPU!",SCREEN_W/2,260,5,colorGan);
            else
                drawTextCentered(framebuf,"GANA JUGADOR 2!",SCREEN_W/2,260,5,colorGan);
            if (parpadeo<40){
                drawTextCentered(framebuf,"A - JUGAR DE NUEVO",SCREEN_W/2,430,3,COLOR_WHITE);
                drawTextCentered(framebuf,"B - MENU",          SCREEN_W/2,480,3,COLOR_WHITE);
            }
            if (CONFIRMAR(kDown1)||CONFIRMAR(kDown2)){
                detenerMusica();
                estado=CONTEO;conteoNum=3;conteoTimer=60;
                score1=0;score2=0;
                p1y=SCREEN_H/2-PADDLE_H/2;p2y=SCREEN_H/2-PADDLE_H/2;
                resetPelota(&bx,&by,&bdx,&bdy,&velocidad,-1);
                playBeep(600,100,0.3f);
            }
            if (kDown1&HidNpadButton_B||kDown2&HidNpadButton_B){
                menuMusicaIniciada=false;estado=PANTALLA_INICIO;
            }

        } else { // JUGANDO
            HidAnalogStickState stick1=padGetStickPos(&pad1,0);
            HidAnalogStickState stick2=padGetStickPos(&pad2,1);

            if (kDown1&HidNpadButton_Minus||kDown1&HidNpadButton_Plus||
                kDown2&HidNpadButton_Minus||kDown2&HidNpadButton_Plus)
                {estado=PAUSADO;selMenu=0;}

            moverPaleta(&p1y,stick1,k1);

            if (modo==MODO_2P) {
                moverPaleta(&p2y,stick2,k2);
            } else {
                actualizarCPU(&p2y,by,bdy,bdx,dificultad);
            }

            bx+=bdx; by+=bdy;

            if (by<=0){by=0;bdy=-bdy;playBeep(440,50,0.3f);}
            if (by>=SCREEN_H-BALL_SIZE){by=SCREEN_H-BALL_SIZE;bdy=-bdy;playBeep(440,50,0.3f);}

            if (bx<=60&&bx>=40&&by+BALL_SIZE>=p1y&&by<=p1y+PADDLE_H){
                float imp=((float)(by+BALL_SIZE/2)-(p1y+PADDLE_H/2))/(PADDLE_H/2);
                if(imp>1.0f)imp=1.0f;if(imp<-1.0f)imp=-1.0f;
                if(velocidad<BALL_SPEED_MAX)velocidad++;
                bdx=velocidad;bdy=(int)(imp*velocidad);
                if(bdy==0)bdy=1;
                playBeep(500,60,0.4f);
            }

            if (bx+BALL_SIZE>=SCREEN_W-60&&bx+BALL_SIZE<=SCREEN_W-40&&
                by+BALL_SIZE>=p2y&&by<=p2y+PADDLE_H){
                float imp=((float)(by+BALL_SIZE/2)-(p2y+PADDLE_H/2))/(PADDLE_H/2);
                if(imp>1.0f)imp=1.0f;if(imp<-1.0f)imp=-1.0f;
                if(velocidad<BALL_SPEED_MAX)velocidad++;
                bdx=-velocidad;bdy=(int)(imp*velocidad);
                if(bdy==0)bdy=1;
                playBeep(500,60,0.4f);
            }

            if (bx<0){
                score2++;flashTimer=8;flashColor=COLOR_RED;
                playBeep(200,300,0.5f);
                if(score2>=MAX_PUNTOS){ganador=2;estado=VICTORIA;iniciarConfeti();iniciarVictoria();}
                else{estado=CONTEO;conteoNum=3;conteoTimer=60;resetPelota(&bx,&by,&bdx,&bdy,&velocidad,-1);playBeep(600,100,0.3f);}
            }
            if (bx>SCREEN_W){
                score1++;flashTimer=8;flashColor=COLOR_BLUE;
                playBeep(200,300,0.5f);
                if(score1>=MAX_PUNTOS){ganador=1;estado=VICTORIA;iniciarConfeti();iniciarVictoria();}
                else{estado=CONTEO;conteoNum=3;conteoTimer=60;resetPelota(&bx,&by,&bdx,&bdy,&velocidad,1);playBeep(600,100,0.3f);}
            }

            drawLine(framebuf,SCREEN_W/2,COLOR_WHITE);
            drawRect(framebuf,40,p1y,PADDLE_W,PADDLE_H,COLOR_BLUE);
            drawRect(framebuf,SCREEN_W-60,p2y,PADDLE_W,PADDLE_H,COLOR_RED);
            drawRect(framebuf,bx,by,BALL_SIZE,BALL_SIZE,colorPelota(velocidad));
            drawNumberCentered(framebuf,score1,SCREEN_W/2-100,20,6,COLOR_BLUE);
            drawNumberCentered(framebuf,score2,SCREEN_W/2+100,20,6,COLOR_RED);

            if (modo==MODO_CPU){
                char difStr[20];
                if(dificultad==DIFICULTAD_FACIL) strcpy(difStr,"CPU: FACIL");
                else if(dificultad==DIFICULTAD_MEDIO) strcpy(difStr,"CPU: MEDIO");
                else strcpy(difStr,"CPU: DIFICIL");
                drawText(framebuf,difStr,SCREEN_W-220,SCREEN_H-30,2,COLOR_GRAY);
            }

            if (flashTimer>0){flashPantalla(framebuf,flashColor,flashTimer);flashTimer--;}
        }

        framebufferEnd(&fb);
    }

    exitAudio();
    framebufferClose(&fb);
    return 0;
}
