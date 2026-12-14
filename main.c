/* Arena Gladiador - prototipo 1: arena 3D, movimento, camara e colisoes */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <math.h>

PSP_MODULE_INFO("ArenaGladiador", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

#define ARENA 20.0f   /* metade do tamanho da arena */
#define RAIO  0.45f   /* raio do jogador */
#define RGB(r,g,b) (0xFF000000u | ((b) << 16) | ((g) << 8) | (r))

static unsigned int __attribute__((aligned(16))) lista[262144];
static volatile int sair = 0;

typedef struct { unsigned int cor; float x, y, z; } Vertice;
typedef struct { float x, z, lx, lz, altura; unsigned int cor; } Obstaculo;

/* x, z = centro; lx, lz = metade da largura. Mude aqui para editar o mapa. */
static const Obstaculo obstaculos[] = {
    {  0,   0, 2.0f, 2.0f, 1.2f, RGB(115,112,105) },  /* rocha central */
    { -8,  -6, 1.0f, 1.0f, 2.0f, RGB(130, 92, 50) },  /* caixas */
    {  8,   6, 1.0f, 1.0f, 2.0f, RGB(130, 92, 50) },
    { -6,   8, 3.0f, 0.5f, 2.5f, RGB(140,135,125) },  /* muros */
    {  6,  -8, 3.0f, 0.5f, 2.5f, RGB(140,135,125) },
    { 12,  -3, 1.4f, 1.2f, 0.9f, RGB(105,102, 96) },  /* pedras */
    {-12,   3, 1.4f, 1.2f, 0.9f, RGB(105,102, 96) },
};
#define N_OBST (int)(sizeof(obstaculos) / sizeof(obstaculos[0]))

static unsigned int sombra(unsigned int c, float f)
{
    int r = (int)((c & 255) * f), g = (int)(((c >> 8) & 255) * f), b = (int)(((c >> 16) & 255) * f);
    return RGB(r, g, b);
}

/* Caixa com base em y, centro (x,z) e meias larguras (lx,lz) */
static void caixa(float x, float y, float z, float lx, float h, float lz, unsigned int cor)
{
    static const unsigned char faces[6][4] = {
        {4,5,7,6}, {0,1,3,2}, {1,3,7,5}, {0,2,6,4}, {2,3,7,6}, {0,1,5,4}
    };
    static const float luz[6] = { 1.0f, 0.4f, 0.8f, 0.6f, 0.7f, 0.5f };
    static const int ordem[6] = { 0,1,2, 0,2,3 };
    Vertice *v = (Vertice *)sceGuGetMemory(36 * sizeof(Vertice));
    int f, i, n = 0;

    for (f = 0; f < 6; f++) {
        for (i = 0; i < 6; i++) {
            int k = faces[f][ordem[i]];
            v[n].cor = sombra(cor, luz[f]);
            v[n].x = x + ((k & 1) ? lx : -lx);
            v[n].y = y + ((k & 4) ? h : 0);
            v[n].z = z + ((k & 2) ? lz : -lz);
            n++;
        }
    }
    sceGumDrawArray(GU_TRIANGLES,
        GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 36, 0, v);
}

static void chao(void)
{
    int i, j, k;
    static const int dx[6] = {0,1,1, 0,1,0}, dz[6] = {0,0,1, 0,1,1};
    for (i = -10; i < 10; i++) {
        for (j = -10; j < 10; j++) {
            Vertice *v = (Vertice *)sceGuGetMemory(6 * sizeof(Vertice));
            int tom = ((i * 7 + j * 13) & 3) * 6;  /* variacao da terra */
            for (k = 0; k < 6; k++) {
                v[k].cor = RGB(112 + tom, 96 + tom, 66 + tom);
                v[k].x = (i + dx[k]) * 2.0f;
                v[k].y = 0;
                v[k].z = (j + dz[k]) * 2.0f;
            }
            sceGumDrawArray(GU_TRIANGLES,
                GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D, 6, 0, v);
        }
    }
}

static void muralhas(void)
{
    int i;
    for (i = -10; i < 10; i++) {
        float p = i * 2.0f + 1.0f;
        unsigned int c = (i & 1) ? RGB(96,92,84) : RGB(108,103,94);
        caixa(p, 0, -ARENA - 0.5f, 1.0f, 3.0f, 0.5f, c);
        caixa(p, 0,  ARENA + 0.5f, 1.0f, 3.0f, 0.5f, c);
        caixa(-ARENA - 0.5f, 0, p, 0.5f, 3.0f, 1.0f, c);
        caixa( ARENA + 0.5f, 0, p, 0.5f, 3.0f, 1.0f, c);
    }
}

static void boneco(float x, float z, float ang, unsigned int roupa)
{
    ScePspFVector3 pos = { x, 0, z };
    sceGumPushMatrix();
    sceGumTranslate(&pos);
    sceGumRotateY(ang);
    caixa(-0.18f, 0.0f, 0, 0.13f, 0.75f, 0.15f, RGB(45,45,40));    /* pernas */
    caixa( 0.18f, 0.0f, 0, 0.13f, 0.75f, 0.15f, RGB(45,45,40));
    caixa( 0.0f, 0.75f, 0, 0.34f, 0.70f, 0.20f, roupa);            /* tronco */
    caixa(-0.45f, 0.80f, 0, 0.10f, 0.62f, 0.12f, roupa);           /* bracos */
    caixa( 0.45f, 0.80f, 0, 0.10f, 0.62f, 0.12f, roupa);
    caixa( 0.0f, 1.48f, 0, 0.22f, 0.40f, 0.20f, RGB(150,105,75));  /* cabeca */
    caixa( 0.3f, 1.05f, 0.45f, 0.07f, 0.12f, 0.45f, RGB(30,30,30));/* arma */
    sceGumPopMatrix();
}

/* 1 se o jogador em (x,z) toca num obstaculo, muralha ou no adversario */
static int bloqueado(float x, float z, float ox, float oz)
{
    int i;
    if (fabsf(x) > ARENA - RAIO || fabsf(z) > ARENA - RAIO) return 1;
    for (i = 0; i < N_OBST; i++) {
        const Obstaculo *o = &obstaculos[i];
        if (fabsf(x - o->x) < o->lx + RAIO && fabsf(z - o->z) < o->lz + RAIO) return 1;
    }
    return (x - ox) * (x - ox) + (z - oz) * (z - oz) < 4 * RAIO * RAIO;
}

static int ao_sair(int a, int b, void *c) { sair = 1; return 0; }

static int thread_callbacks(SceSize args, void *argp)
{
    int id = sceKernelCreateCallback("sair", ao_sair, NULL);
    sceKernelRegisterExitCallback(id);
    sceKernelSleepThreadCB();
    return 0;
}

static void iniciar_graficos(void)
{
    sceGuInit();
    sceGuStart(GU_DIRECT, lista);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, 512);
    sceGuDispBuffer(480, 272, (void *)0x88000, 512);
    sceGuDepthBuffer((void *)0x110000, 512);
    sceGuOffset(2048 - 240, 2048 - 136);
    sceGuViewport(2048, 2048, 480, 272);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, 480, 272);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_CLIP_PLANES);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_FOG);
    sceGuFog(20.0f, 55.0f, RGB(170,180,185));  /* nevoeiro da profundidade */
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

int main(void)
{
    float x = 0, z = 12, ang = GU_PI, cam = GU_PI;
    const float ox = 0, oz = -12;  /* adversario (parado nesta versao) */
    SceCtrlData pad;
    int th = sceKernelCreateThread("callbacks", thread_callbacks, 0x11, 0x1000, 0, 0);

    if (th >= 0) sceKernelStartThread(th, 0, 0);
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    iniciar_graficos();

    while (!sair) {
        float ax, az, frente, lado, nx, nz;
        sceCtrlReadBufferPositive(&pad, 1);

        /* L e R rodam a camara; analogico move */
        if (pad.Buttons & PSP_CTRL_LTRIGGER) cam += 0.045f;
        if (pad.Buttons & PSP_CTRL_RTRIGGER) cam -= 0.045f;
        ax = (pad.Lx - 128) / 128.0f;
        az = (pad.Ly - 128) / 128.0f;
        if (fabsf(ax) < 0.25f) ax = 0;  /* zona morta */
        if (fabsf(az) < 0.25f) az = 0;

        frente = -az;
        lado = ax;
        nx = (sinf(cam) * frente - cosf(cam) * lado) * 0.12f;
        nz = (cosf(cam) * frente + sinf(cam) * lado) * 0.12f;
        if (nx != 0 || nz != 0) ang = atan2f(nx, nz);
        if (!bloqueado(x + nx, z, ox, oz)) x += nx;  /* eixos separados: */
        if (!bloqueado(x, z + nz, ox, oz)) z += nz;  /* desliza na parede */

        sceGuStart(GU_DIRECT, lista);
        sceGuClearColor(RGB(170,180,185));
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(65.0f, 16.0f / 9.0f, 0.5f, 100.0f);

        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();
        {
            ScePspFVector3 olho = { x - sinf(cam) * 5.0f, 3.5f, z - cosf(cam) * 5.0f };
            ScePspFVector3 alvo = { x, 1.3f, z };
            ScePspFVector3 cima = { 0, 1, 0 };
            sceGumLookAt(&olho, &alvo, &cima);
        }

        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        chao();
        muralhas();
        {
            int i;
            for (i = 0; i < N_OBST; i++) {
                const Obstaculo *o = &obstaculos[i];
                caixa(o->x, 0, o->z, o->lx, o->altura, o->lz, o->cor);
            }
        }
        boneco(x, z, ang, RGB(70,95,60));
        boneco(ox, oz, 0, RGB(140,50,40));

        sceGuFinish();
        sceGuSync(0, 0);
        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }

    sceGuTerm();
    sceKernelExitGame();
    return 0;
}
