/*
 * Sistema Solar simplificado - Sol, Terra, Lua e Marte
 * C + OpenGL (GLUT/GLU)
 *
 * REQUISITOS ATENDIDOS
 *   1) Transformacoes geometricas: translacao (orbitas, pan), rotacao (orbita,
 *      rotacao dos planetas, inclinacao do eixo, camera) e escala (tamanho da Terra)
 *   2) Cor: cores dos materiais, da luz (4 cores), das orbitas, do HUD, das estrelas
 *   3) Iluminacao: luz ambiente/difusa/especular, posicional (no Sol), atenuacao,
 *      luz ambiente global, materiais, smooth/flat
 *   4) Textura: texturas procedurais geradas no codigo (Sol, Terra, Lua, Marte),
 *      com mipmaps, coordenadas via gluQuadricTexture (nao precisa de arquivo de imagem)
 *   5) Interacao: mouse (arrastar, botao direito, roda) e teclado
 *
 * Compilar (Linux):
 *   gcc sol_terra_completo.c -o sol_terra_completo -lglut -lGLU -lGL -lm
 *
 * Dependencias (Ubuntu/Debian):
 *   sudo apt install freeglut3-dev build-essential
 *
 * CONTROLES
 *   Mouse esquerdo (arrastar) ... gira a camera
 *   Mouse direito (arrastar) .... move (pan) a cena
 *   Roda do mouse ............... zoom
 *   Setas / PgUp / PgDn ......... camera (giro / zoom)
 *   ESPACO ...................... pausa
 *   + / - ....................... velocidade da simulacao
 *   [ / ] ....................... escala (tamanho) da Terra
 *   O ........................... mostra/esconde orbitas
 *   L ........................... liga/desliga iluminacao
 *   A / D / E ................... liga/desliga luz ambiente / difusa / especular
 *   T ........................... liga/desliga atenuacao da luz
 *   C ........................... troca a cor da luz
 *   S ........................... sombreamento smooth / flat
 *   X ........................... liga/desliga texturas (mostra cores puras)
 *   R ........................... reseta camera e escala
 *   ESC ......................... sai
 */

#include <GL/glut.h>
#include <GL/glu.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define PI 3.14159265358979f

/* ================================================================
 *  ESTADO GLOBAL
 * ================================================================ */

/* Simulacao */
static float anguloOrbita = 0.0f;   /* Terra na orbita */
static float anguloMarte = 90.0f;   /* Marte na orbita */
static float anguloRotacao = 0.0f;  /* rotacao dos planetas no proprio eixo */
static float anguloLua = 0.0f;
static float velocidade = 1.0f;
static int pausado = 0;
static int mostrarOrbita = 1;
static float escalaTerra = 1.0f;    /* transformacao de ESCALA controlada pelo usuario */

/* Iluminacao */
static int luzLigada = 1;
static int usaAmbiente = 1;
static int usaDifusa = 1;
static int usaEspecular = 1;
static int sombreamentoSuave = 1;
static int usaAtenuacao = 0;
static int indiceCorLuz = 0;

/* Textura */
static int usaTextura = 1;
static GLuint texSol, texTerra, texLua, texMarte;
static GLUquadric *quadrica;

/* Camera e mouse */
static float camAzimute = 0.0f;
static float camElevacao = 30.0f;
static float camDistancia = 24.0f;
static float panX = 0.0f, panY = 0.0f;
static int botaoMouse = -1;
static int mouseX = 0, mouseY = 0;
static int largura = 1000, altura = 700;

/* Estrelas de fundo */
#define N_ESTRELAS 600
static float estrelas[N_ESTRELAS][3];

/* Medidas (fora de escala, so pra ficar visivel) */
static const float RAIO_SOL = 2.0f;
static const float RAIO_TERRA = 0.7f;
static const float RAIO_LUA = 0.2f;
static const float RAIO_MARTE = 0.5f;
static const float DIST_TERRA = 8.0f;
static const float DIST_MARTE = 12.5f;
static const float DIST_LUA = 1.3f;

/* Cores da luz do Sol (difusa/especular): branca, amarela, vermelha, azul */
static const GLfloat CORES_LUZ[4][4] = {
    {1.00f, 0.95f, 0.85f, 1.0f},
    {1.00f, 0.90f, 0.30f, 1.0f},
    {1.00f, 0.30f, 0.20f, 1.0f},
    {0.40f, 0.60f, 1.00f, 1.0f}
};
static const char *NOMES_LUZ[4] = {"branca", "amarela", "vermelha", "azul"};

/* ================================================================
 *  TEXTURAS PROCEDURAIS (ruido fractal em 3D amostrado na esfera)
 * ================================================================ */

static float hash3(int x, int y, int z)
{
    unsigned int h = (unsigned int)x * 374761393u
                   + (unsigned int)y * 668265263u
                   + (unsigned int)z * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= (h >> 16);
    return (h & 0xFFFFFF) / (float)0xFFFFFF;
}

static float suaviza(float t) { return t * t * (3.0f - 2.0f * t); }
static float mistura(float a, float b, float t) { return a + (b - a) * t; }

static float ruido3(float x, float y, float z)
{
    int xi = (int)floorf(x), yi = (int)floorf(y), zi = (int)floorf(z);
    float fx = suaviza(x - xi), fy = suaviza(y - yi), fz = suaviza(z - zi);
    float c000 = hash3(xi, yi, zi),         c100 = hash3(xi + 1, yi, zi);
    float c010 = hash3(xi, yi + 1, zi),     c110 = hash3(xi + 1, yi + 1, zi);
    float c001 = hash3(xi, yi, zi + 1),     c101 = hash3(xi + 1, yi, zi + 1);
    float c011 = hash3(xi, yi + 1, zi + 1), c111 = hash3(xi + 1, yi + 1, zi + 1);
    float x00 = mistura(c000, c100, fx), x10 = mistura(c010, c110, fx);
    float x01 = mistura(c001, c101, fx), x11 = mistura(c011, c111, fx);
    return mistura(mistura(x00, x10, fy), mistura(x01, x11, fy), fz);
}

/* Soma de varias "oitavas" de ruido: resultado entre 0 e 1 */
static float fbm(float x, float y, float z, int oitavas)
{
    float soma = 0.0f, amp = 0.5f, total = 0.0f;
    int i;
    for (i = 0; i < oitavas; i++) {
        soma += amp * ruido3(x, y, z);
        total += amp;
        x *= 2.0f; y *= 2.0f; z *= 2.0f;
        amp *= 0.5f;
    }
    return soma / total;
}

static unsigned char byteCor(float v)
{
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    return (unsigned char)(v * 255.0f);
}

/* tipo: 0 = Sol, 1 = Terra, 2 = Lua, 3 = Marte */
static GLuint criaTextura(int tipo)
{
    const int W = 512, H = 256;
    unsigned char *dados = (unsigned char *)malloc(W * H * 3);
    GLuint id;
    int i, j;

    for (j = 0; j < H; j++) {
        for (i = 0; i < W; i++) {
            float lon = 2.0f * PI * i / W;
            float lat = PI * ((float)j / (H - 1) - 0.5f);
            /* ponto na esfera unitaria (assim a textura fecha sem emenda) */
            float x = cosf(lat) * cosf(lon);
            float y = sinf(lat);
            float z = cosf(lat) * sinf(lon);
            float r, g, b, n;

            if (tipo == 0) {                       /* Sol: manchas laranja/amarelas */
                n = fbm(x * 4 + 3, y * 4, z * 4, 5);
                r = 1.0f;
                g = 0.35f + 0.65f * n;
                b = 0.05f + 0.25f * n * n;
            } else if (tipo == 1) {                /* Terra: oceanos, continentes, gelo */
                n = fbm(x * 2.2f + 10, y * 2.2f, z * 2.2f, 6);
                if (fabsf(lat) > 1.25f + 0.15f * (n - 0.5f)) {      /* calotas polares */
                    r = g = b = 0.95f;
                } else if (n < 0.5f) {                               /* oceano */
                    float p = n / 0.5f;
                    r = 0.02f + 0.05f * p;
                    g = 0.10f + 0.25f * p;
                    b = 0.40f + 0.45f * p;
                } else {                                             /* terra firme */
                    float t = (n - 0.5f) / 0.5f;
                    r = 0.12f + 0.55f * t;
                    g = 0.50f - 0.15f * t;
                    b = 0.10f + 0.10f * t;
                }
            } else if (tipo == 2) {                /* Lua: cinza com "crateras" */
                n = fbm(x * 6 + 7, y * 6, z * 6, 6);
                r = g = b = 0.30f + 0.55f * n;
            } else {                               /* Marte: avermelhado */
                n = fbm(x * 3 + 20, y * 3, z * 3, 5);
                r = 0.60f + 0.40f * n;
                g = 0.22f + 0.22f * n;
                b = 0.08f + 0.10f * n;
                if (fabsf(lat) > 1.45f) r = g = b = 0.92f;          /* gelo nos polos */
            }
            dados[(j * W + i) * 3 + 0] = byteCor(r);
            dados[(j * W + i) * 3 + 1] = byteCor(g);
            dados[(j * W + i) * 3 + 2] = byteCor(b);
        }
    }

    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    gluBuild2DMipmaps(GL_TEXTURE_2D, GL_RGB, W, H, GL_RGB, GL_UNSIGNED_BYTE, dados);
    free(dados);
    return id;
}

/* ================================================================
 *  ILUMINACAO
 * ================================================================ */

static void configuraLuz(void)
{
    GLfloat ambiente[] = {0.20f, 0.20f, 0.20f, 1.0f};
    GLfloat zero[]     = {0.0f, 0.0f, 0.0f, 1.0f};
    GLfloat posicao[]  = {0.0f, 0.0f, 0.0f, 1.0f};   /* w=1: luz posicional, no Sol */
    const GLfloat *cor = CORES_LUZ[indiceCorLuz];

    glLightfv(GL_LIGHT0, GL_AMBIENT,  usaAmbiente  ? ambiente : zero);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  usaDifusa    ? cor      : zero);
    glLightfv(GL_LIGHT0, GL_SPECULAR, usaEspecular ? cor      : zero);

    /* Atenuacao: intensidade = 1 / (kc + kl*d + kq*d^2) */
    glLightf(GL_LIGHT0, GL_CONSTANT_ATTENUATION,  1.0f);
    glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION,    usaAtenuacao ? 0.02f  : 0.0f);
    glLightf(GL_LIGHT0, GL_QUADRATIC_ATTENUATION, usaAtenuacao ? 0.005f : 0.0f);

    /* A posicao so vale depois do gluLookAt (e transformada pela MODELVIEW) */
    glLightfv(GL_LIGHT0, GL_POSITION, posicao);
}

static void aplicaEstadoIluminacao(void)
{
    if (luzLigada) glEnable(GL_LIGHTING);
    else           glDisable(GL_LIGHTING);
    glShadeModel(sombreamentoSuave ? GL_SMOOTH : GL_FLAT);
}

/*
 * Material do objeto. Com textura ligada, a cor base vira branca para a
 * textura aparecer sem ser tingida (GL_MODULATE multiplica material x textura).
 * Com textura desligada, usa a cor base do objeto (requisito "Cor").
 */
static void materialObjeto(const GLfloat *cor, GLfloat especular, GLfloat brilho,
                           const GLfloat *emissao)
{
    GLfloat dif[4], amb[4], esp[4];
    int k;
    for (k = 0; k < 3; k++) {
        dif[k] = usaTextura ? 1.0f : cor[k];
        amb[k] = dif[k] * 0.25f;
        esp[k] = especular;
    }
    dif[3] = amb[3] = esp[3] = 1.0f;

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT,   amb);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE,   dif);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR,  esp);
    glMaterialf (GL_FRONT_AND_BACK, GL_SHININESS, brilho);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION,  emissao);

    /* cor "direta" (usada quando a iluminacao esta desligada) */
    if (usaTextura) glColor3f(1.0f, 1.0f, 1.0f);
    else            glColor3fv(cor);
}

/* Esfera com coordenadas de textura */
static void esfera(float raio, GLuint tex, int fatias)
{
    if (usaTextura) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, tex);
    }
    gluSphere(quadrica, raio, fatias, fatias);
    glDisable(GL_TEXTURE_2D);
}

/* ================================================================
 *  DESENHO
 * ================================================================ */

static void desenhaEstrelas(void)
{
    int i;
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glPointSize(1.6f);
    glColor3f(0.9f, 0.9f, 1.0f);
    glBegin(GL_POINTS);
    for (i = 0; i < N_ESTRELAS; i++)
        glVertex3fv(estrelas[i]);
    glEnd();
}

static void desenhaOrbita(float raio, float r, float g, float b)
{
    int i;
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glColor3f(r, g, b);
    glBegin(GL_LINE_LOOP);
    for (i = 0; i < 128; i++) {
        float a = 2.0f * PI * i / 128.0f;
        glVertex3f(raio * cosf(a), 0.0f, raio * sinf(a));
    }
    glEnd();
}

static void desenhaSol(void)
{
    const GLfloat corSol[]   = {1.0f, 0.85f, 0.10f};
    const GLfloat emissao[]  = {1.0f, 1.0f, 1.0f, 1.0f};
    const GLfloat emissaoCor[] = {1.0f, 0.85f, 0.10f, 1.0f};

    /* O Sol e a fonte de luz: so tem emissao (brilha sozinho) */
    GLfloat zero[] = {0.0f, 0.0f, 0.0f, 1.0f};
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT,  zero);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE,  zero);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zero);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, usaTextura ? emissao : emissaoCor);
    if (usaTextura) glColor3f(1.0f, 1.0f, 1.0f);
    else            glColor3fv(corSol);

    glPushMatrix();
    glRotatef(anguloRotacao * 0.1f, 0, 1, 0);   /* Sol gira devagar */
    glRotatef(-90.0f, 1, 0, 0);
    esfera(RAIO_SOL, texSol, 64);
    glPopMatrix();
}

static void desenhaTerra(void)
{
    const GLfloat corTerra[] = {0.10f, 0.35f, 0.90f};
    const GLfloat corLua[]   = {0.70f, 0.70f, 0.70f};
    const GLfloat semEmissao[] = {0.0f, 0.0f, 0.0f, 1.0f};

    glPushMatrix();

    /* TRANSLACAO + ROTACAO: orbita ao redor do Sol */
    glRotatef(anguloOrbita, 0, 1, 0);
    glTranslatef(DIST_TERRA, 0.0f, 0.0f);

    /* Lua: orbita a Terra (nao herda rotacao/inclinacao/escala da Terra) */
    glPushMatrix();
    glRotatef(anguloLua, 0, 1, 0);
    glTranslatef(DIST_LUA * escalaTerra + RAIO_TERRA * escalaTerra, 0.0f, 0.0f);
    glRotatef(-90.0f, 1, 0, 0);
    materialObjeto(corLua, 0.05f, 5.0f, semEmissao);
    esfera(RAIO_LUA, texLua, 32);
    glPopMatrix();

    /* ESCALA (controlada por [ e ]) */
    glScalef(escalaTerra, escalaTerra, escalaTerra);

    /* Inclinacao do eixo (23.5 graus) e rotacao em torno do proprio eixo */
    glRotatef(23.5f, 0, 0, 1);
    glRotatef(anguloRotacao, 0, 1, 0);
    glRotatef(-90.0f, 1, 0, 0);   /* polos da esfera ficam no eixo Y */

    materialObjeto(corTerra, 0.6f, 60.0f, semEmissao);
    esfera(RAIO_TERRA, texTerra, 48);

    glPopMatrix();
}

static void desenhaMarte(void)
{
    const GLfloat corMarte[] = {0.85f, 0.35f, 0.15f};
    const GLfloat semEmissao[] = {0.0f, 0.0f, 0.0f, 1.0f};

    glPushMatrix();
    glRotatef(anguloMarte, 0, 1, 0);
    glTranslatef(DIST_MARTE, 0.0f, 0.0f);
    glRotatef(25.0f, 0, 0, 1);
    glRotatef(anguloRotacao * 0.97f, 0, 1, 0);
    glRotatef(-90.0f, 1, 0, 0);
    materialObjeto(corMarte, 0.1f, 8.0f, semEmissao);
    esfera(RAIO_MARTE, texMarte, 40);
    glPopMatrix();
}

/* ---------- HUD (texto na tela) ---------- */

static void texto(float x, float y, const char *s)
{
    glRasterPos2f(x, y);
    for (; *s; s++)
        glutBitmapCharacter(GLUT_BITMAP_8_BY_13, *s);
}

static void desenhaHUD(void)
{
    char buf[200];

    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_DEPTH_TEST);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    gluOrtho2D(0, largura, 0, altura);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glColor3f(1.0f, 1.0f, 0.6f);
    snprintf(buf, sizeof(buf), "Velocidade: %.2fx %s   Escala da Terra: %.2fx",
             velocidade, pausado ? "(PAUSADO)" : "", escalaTerra);
    texto(10, altura - 20, buf);

    snprintf(buf, sizeof(buf), "Luz: %s | ambiente:%s difusa:%s especular:%s atenuacao:%s | cor da luz: %s",
             luzLigada ? "ON" : "OFF", usaAmbiente ? "on" : "off", usaDifusa ? "on" : "off",
             usaEspecular ? "on" : "off", usaAtenuacao ? "on" : "off", NOMES_LUZ[indiceCorLuz]);
    texto(10, altura - 38, buf);

    snprintf(buf, sizeof(buf), "Textura: %s | Sombreamento: %s",
             usaTextura ? "ON" : "OFF (cores puras)", sombreamentoSuave ? "smooth" : "flat");
    texto(10, altura - 56, buf);

    glColor3f(0.7f, 0.9f, 1.0f);
    texto(10, 10, "Mouse: esq=gira | dir=move | roda=zoom   Teclas: L A D E T C S X O [ ] + - ESPACO R ESC");

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}

static void display(void)
{
    float ea = camElevacao * PI / 180.0f;
    float az = camAzimute * PI / 180.0f;
    float cx = camDistancia * cosf(ea) * sinf(az);
    float cy = camDistancia * sinf(ea);
    float cz = camDistancia * cosf(ea) * cosf(az);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(panX, panY, 0.0f);            /* TRANSLACAO da cena (pan) */
    gluLookAt(cx, cy, cz, 0, 0, 0, 0, 1, 0);

    desenhaEstrelas();

    aplicaEstadoIluminacao();
    configuraLuz();                            /* depois do gluLookAt */

    if (mostrarOrbita) {
        desenhaOrbita(DIST_TERRA, 0.3f, 0.5f, 0.9f);
        desenhaOrbita(DIST_MARTE, 0.8f, 0.4f, 0.3f);
        aplicaEstadoIluminacao();              /* religa a luz apos desenhar as linhas */
    }

    desenhaSol();
    desenhaTerra();
    desenhaMarte();

    desenhaHUD();
    glutSwapBuffers();
}

static void reshape(int w, int h)
{
    if (h == 0) h = 1;
    largura = w;
    altura = h;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)w / h, 0.1, 300.0);
    glMatrixMode(GL_MODELVIEW);
}

static void timer(int valor)
{
    (void)valor;
    if (!pausado) {
        anguloOrbita += 0.25f * velocidade;
        anguloMarte += 0.13f * velocidade;
        anguloRotacao += 6.0f * velocidade;
        anguloLua += 3.0f * velocidade;
        if (anguloOrbita >= 360.0f) anguloOrbita -= 360.0f;
        if (anguloMarte >= 360.0f) anguloMarte -= 360.0f;
        if (anguloRotacao >= 360.0f) anguloRotacao -= 360.0f;
        if (anguloLua >= 360.0f) anguloLua -= 360.0f;
    }
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

/* ================================================================
 *  INTERACAO
 * ================================================================ */

static void limitaCamera(void)
{
    if (camElevacao > 89.0f) camElevacao = 89.0f;
    if (camElevacao < -89.0f) camElevacao = -89.0f;
    if (camDistancia < 6.0f) camDistancia = 6.0f;
    if (camDistancia > 70.0f) camDistancia = 70.0f;
    if (escalaTerra < 0.4f) escalaTerra = 0.4f;
    if (escalaTerra > 3.0f) escalaTerra = 3.0f;
}

static void mouse(int botao, int estado, int x, int y)
{
    if (estado == GLUT_DOWN) {
        if (botao == 3)      camDistancia -= 1.5f;   /* roda para cima: aproxima */
        else if (botao == 4) camDistancia += 1.5f;   /* roda para baixo: afasta */
        else { botaoMouse = botao; mouseX = x; mouseY = y; }
    } else if (botao == botaoMouse) {
        botaoMouse = -1;
    }
    limitaCamera();
}

static void movimentoMouse(int x, int y)
{
    int dx = x - mouseX;
    int dy = y - mouseY;

    if (botaoMouse == GLUT_LEFT_BUTTON) {            /* ROTACAO da camera */
        camAzimute -= dx * 0.4f;
        camElevacao += dy * 0.4f;
    } else if (botaoMouse == GLUT_RIGHT_BUTTON) {    /* TRANSLACAO da cena */
        panX += dx * 0.02f;
        panY -= dy * 0.02f;
    }
    mouseX = x;
    mouseY = y;
    limitaCamera();
}

static void teclado(unsigned char tecla, int x, int y)
{
    (void)x; (void)y;
    switch (tecla) {
    case 27: exit(0); break;
    case ' ': pausado = !pausado; break;
    case '+': case '=': velocidade *= 1.25f; break;
    case '-': case '_': velocidade /= 1.25f; break;
    case '[': escalaTerra /= 1.15f; break;
    case ']': escalaTerra *= 1.15f; break;
    case 'o': case 'O': mostrarOrbita = !mostrarOrbita; break;
    case 'l': case 'L': luzLigada = !luzLigada; break;
    case 'a': case 'A': usaAmbiente = !usaAmbiente; break;
    case 'd': case 'D': usaDifusa = !usaDifusa; break;
    case 'e': case 'E': usaEspecular = !usaEspecular; break;
    case 't': case 'T': usaAtenuacao = !usaAtenuacao; break;
    case 'c': case 'C': indiceCorLuz = (indiceCorLuz + 1) % 4; break;
    case 's': case 'S': sombreamentoSuave = !sombreamentoSuave; break;
    case 'x': case 'X': usaTextura = !usaTextura; break;
    case 'r': case 'R':
        camAzimute = 0.0f; camElevacao = 30.0f; camDistancia = 24.0f;
        panX = panY = 0.0f; escalaTerra = 1.0f;
        break;
    }
    limitaCamera();
}

static void especiais(int tecla, int x, int y)
{
    (void)x; (void)y;
    switch (tecla) {
    case GLUT_KEY_LEFT:      camAzimute -= 3.0f; break;
    case GLUT_KEY_RIGHT:     camAzimute += 3.0f; break;
    case GLUT_KEY_UP:        camElevacao += 3.0f; break;
    case GLUT_KEY_DOWN:      camElevacao -= 3.0f; break;
    case GLUT_KEY_PAGE_UP:   camDistancia -= 1.0f; break;
    case GLUT_KEY_PAGE_DOWN: camDistancia += 1.0f; break;
    }
    limitaCamera();
}

/* ================================================================
 *  INICIALIZACAO
 * ================================================================ */

static void iniciaEstrelas(void)
{
    int i;
    srand(42);
    for (i = 0; i < N_ESTRELAS; i++) {
        float z = 2.0f * (rand() / (float)RAND_MAX) - 1.0f;
        float a = 2.0f * PI * (rand() / (float)RAND_MAX);
        float s = sqrtf(1.0f - z * z);
        estrelas[i][0] = 120.0f * s * cosf(a);
        estrelas[i][1] = 120.0f * z;
        estrelas[i][2] = 120.0f * s * sinf(a);
    }
}

static void iniciaOpenGL(void)
{
    GLfloat ambienteGlobal[] = {0.08f, 0.08f, 0.10f, 1.0f};

    glClearColor(0.0f, 0.0f, 0.04f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);          /* normais continuam unitarias mesmo com glScalef */

    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambienteGlobal);
    glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_TRUE);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);

    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

    /* Quadrica gera as normais E as coordenadas de textura da esfera */
    quadrica = gluNewQuadric();
    gluQuadricNormals(quadrica, GLU_SMOOTH);
    gluQuadricTexture(quadrica, GL_TRUE);

    texSol = criaTextura(0);
    texTerra = criaTextura(1);
    texLua = criaTextura(2);
    texMarte = criaTextura(3);

    iniciaEstrelas();
}

int main(int argc, char **argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(largura, altura);
    glutCreateWindow("Sistema Solar - OpenGL");

    iniciaOpenGL();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(teclado);
    glutSpecialFunc(especiais);
    glutMouseFunc(mouse);
    glutMotionFunc(movimentoMouse);
    glutTimerFunc(16, timer, 0);

    printf("Gerando texturas... pronto!\n");
    printf("Mouse: esq=gira | dir=move | roda=zoom\n");
    printf("Teclas: L A D E T C S X O [ ] + - ESPACO R ESC\n");

    glutMainLoop();
    return 0;
}
