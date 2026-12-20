#include <OpenGL/gl.h>
#include <OpenGL/glu.h>
#include <GLUT/glut.h>

#include <cmath>
#include <cstdlib>
#include <cstdio>

// ============================================================
//  ПАРАМЕТРЫ
// ============================================================
const int N = 7;                    // 2^7 + 1 = 129
const int SIZE = (1 << N) + 1;      // 129
const float SCALE = 1.0f;           // шаг по X/Z
const float HEIGHT = 28.0f;         // макс. высота
const float WATER_LEVEL = -3.0f;    // уровень воды

float heights[SIZE][SIZE];

// ============================================================
//  КАМЕРА
// ============================================================
float camX, camY, camZ;
float yaw   = -90.0f;
float pitch = -15.0f;
const float MOVE_STEP = 1.5f;

// ============================================================
//  ДЕРЕВЬЯ
// ============================================================
struct Tree { float x, z, y; float h; };
const int TREE_COUNT = 60;
Tree trees[TREE_COUNT];

// ============================================================
//  ТЕНИ (запекаем в цвет вершин)
// ============================================================
bool isShadowed[SIZE][SIZE];
float sunDirX = 0.4f, sunDirY = 0.8f, sunDirZ = 0.3f;

// ============================================================
//  ГЕНЕРАЦИЯ ЛАНДШАФТА (diamond-square)
// ============================================================
float randUnit()   { return (float)rand() / (float)RAND_MAX; }
float randSigned() { return randUnit() * 2.0f - 1.0f; }

void diamondStep(int x, int y, int step, float scale) {
    float avg = 0; int cnt = 0;
    if (x - step >= 0)    { avg += heights[y][x - step]; cnt++; }
    if (x + step < SIZE)  { avg += heights[y][x + step]; cnt++; }
    if (y - step >= 0)    { avg += heights[y - step][x]; cnt++; }
    if (y + step < SIZE)  { avg += heights[y + step][x]; cnt++; }
    heights[y][x] = avg / cnt + randSigned() * scale;
}

void squareStep(int x, int y, int step, float scale) {
    float avg = 0; int cnt = 0;
    if (x-step>=0 && y-step>=0)   { avg += heights[y-step][x-step]; cnt++; }
    if (x+step<SIZE && y-step>=0) { avg += heights[y-step][x+step]; cnt++; }
    if (x-step>=0 && y+step<SIZE) { avg += heights[y+step][x-step]; cnt++; }
    if (x+step<SIZE && y+step<SIZE){avg += heights[y+step][x+step]; cnt++; }
    heights[y][x] = avg / cnt + randSigned() * scale;
}

void generateTerrain() {
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++)
            heights[y][x] = 0;

    heights[0][0]                 = randSigned() * HEIGHT * 0.5f;
    heights[0][SIZE-1]            = randSigned() * HEIGHT * 0.5f;
    heights[SIZE-1][0]            = randSigned() * HEIGHT * 0.5f;
    heights[SIZE-1][SIZE-1]       = randSigned() * HEIGHT * 0.5f;

    int step = SIZE - 1;
    float scale = HEIGHT;

    while (step > 1) {
        int half = step / 2;
        for (int y = half; y < SIZE; y += step)
            for (int x = half; x < SIZE; x += step)
                diamondStep(x, y, half, scale);

        for (int y = 0; y < SIZE; y += step)
            for (int x = half; x < SIZE; x += step)
                squareStep(x, y, half, scale);

        for (int y = half; y < SIZE; y += step)
            for (int x = 0; x < SIZE; x += step)
                squareStep(x, y, half, scale);

        step = half;
        scale *= 0.52f;
    }

    // обрезка под воду
    for (int y = 0; y < SIZE; y++)
        for (int x = 0; x < SIZE; x++)
            if (heights[y][x] < WATER_LEVEL) heights[y][x] = WATER_LEVEL;
}

// ============================================================
//  БИЛИНЕЙНАЯ ИНТЕРПОЛЯЦИЯ ВЫСОТЫ (для деревьев и теней)
// ============================================================
float heightAt(float x, float z) {
    float fx = x / SCALE;
    float fz = z / SCALE;
    int x0 = (int)floorf(fx);
    int z0 = (int)floorf(fz);
    if (x0 < 0) x0 = 0; if (x0 >= SIZE-1) x0 = SIZE-2;
    if (z0 < 0) z0 = 0; if (z0 >= SIZE-1) z0 = SIZE-2;
    float tx = fx - x0;
    float tz = fz - z0;
    float h00 = heights[z0][x0];
    float h10 = heights[z0][x0+1];
    float h01 = heights[z0+1][x0];
    float h11 = heights[z0+1][x0+1];
    float a = h00 * (1-tx) + h10 * tx;
    float b = h01 * (1-tx) + h11 * tx;
    return a * (1-tz) + b * tz;
}

// ============================================================
//  ТЕНИ — трассировка луча от каждой вершины в сторону солнца
// ============================================================
// проверяем: пересекает ли луч, идущий из точки P в направлении -sunDir,
// поверхность ландшафта
bool rayHitsTerrain(float px, float py, float pz) {
    // идём вдоль луча маленькими шагами
    const float dt = 0.5f;
    const float maxT = 120.0f;
    for (float t = dt; t < maxT; t += dt) {
        float x = px + sunDirX * t;
        float y = py + sunDirY * t;
        float z = pz + sunDirZ * t;

        if (x < 0 || x > (SIZE-1)*SCALE) return false;
        if (z < 0 || z > (SIZE-1)*SCALE) return false;
        if (y > HEIGHT * 2.0f) return false;

        float h = heightAt(x, z);
        if (y < h) return true;
    }
    return false;
}

void computeShadows() {
    for (int y = 0; y < SIZE; y++) {
        for (int x = 0; x < SIZE; x++) {
            float px = x * SCALE;
            float pz = y * SCALE;
            float py = heights[y][x] + 0.05f;
            isShadowed[y][x] = rayHitsTerrain(px, py, pz);
        }
    }
}

// ============================================================
//  ЦВЕТ ПО ВЫСОТЕ (с учётом тени)
// ============================================================
void colorByHeight(float h, bool shadowed) {
    float r, g, b;

    if (h < WATER_LEVEL + 0.2f)      { r=0.10f; g=0.25f; b=0.65f; }
    else if (h < 0.0f)               { r=0.85f; g=0.80f; b=0.55f; }
    else if (h < 6.0f)               { r=0.20f; g=0.55f; b=0.20f; }
    else if (h < 14.0f)              { r=0.45f; g=0.35f; b=0.20f; }
    else                             { r=0.95f; g=0.95f; b=0.98f; }

    if (shadowed) { r *= 0.45f; g *= 0.45f; b *= 0.55f; }

    glColor3f(r, g, b);
}

// ============================================================
//  ДЕРЕВЬЯ / ЕЛИ
// ============================================================
void placeTrees() {
    int placed = 0;
    int tries = 0;
    while (placed < TREE_COUNT && tries < 5000) {
        tries++;
        float x = randUnit() * (SIZE-2) * SCALE + SCALE;
        float z = randUnit() * (SIZE-2) * SCALE + SCALE;
        float y = heightAt(x, z);
        if (y < 1.0f) continue;   // не ставим на воду/песок
        if (y > 20.0f) continue;  // не ставим на снег

        trees[placed].x = x;
        trees[placed].z = z;
        trees[placed].y = y;
        trees[placed].h = 3.0f + randUnit() * 3.0f;
        placed++;
    }
    printf("Trees placed: %d\n", placed);
}

// ель: две треугольные грани крест-накрест
void drawSpruce(float x, float y, float z, float h) {
    glDisable(GL_TEXTURE_2D);
    glColor3f(0.12f, 0.35f, 0.12f);

    float w = h * 0.35f;

    // ствол
    glColor3f(0.35f, 0.22f, 0.12f);
    glBegin(GL_QUADS);
    glNormal3f(0,0,1); glVertex3f(x-0.1f, y,       z);
                       glVertex3f(x+0.1f, y,       z);
                       glVertex3f(x+0.1f, y+h*0.2f, z);
                       glVertex3f(x-0.1f, y+h*0.2f, z);
    glEnd();

    // крона — треугольники крест-накрест
    glColor3f(0.12f, 0.35f, 0.12f);
    glBegin(GL_TRIANGLES);
    // грань 1 (в плоскости XY)
    glNormal3f(0,0,1);
    glVertex3f(x - w, y + h*0.15f, z);
    glVertex3f(x + w, y + h*0.15f, z);
    glVertex3f(x,     y + h,       z);
    // грань 2 (в плоскости ZY)
    glNormal3f(1,0,0);
    glVertex3f(x, y + h*0.15f, z - w);
    glVertex3f(x, y + h*0.15f, z + w);
    glVertex3f(x, y + h,       z);
    glEnd();
}

// ============================================================
//  ОТРИСОВКА ЛАНДШАФТА
// ============================================================
void drawTerrain() {
    glBegin(GL_TRIANGLES);
    for (int y = 0; y < SIZE - 1; y++) {
        for (int x = 0; x < SIZE - 1; x++) {
            float x0 = x * SCALE, x1 = (x+1) * SCALE;
            float z0 = y * SCALE, z1 = (y+1) * SCALE;

            float h00 = heights[y][x];
            float h10 = heights[y][x+1];
            float h01 = heights[y+1][x];
            float h11 = heights[y+1][x+1];

            float nx = (h00 - h10) + (h01 - h11);
            float nz = (h00 - h01) + (h10 - h11);
            float ny = 2.0f * SCALE;
            float len = sqrtf(nx*nx + ny*ny + nz*nz);
            nx/=len; ny/=len; nz/=len;

            glNormal3f(nx, ny, nz);
            colorByHeight(h00, isShadowed[y][x]);     glVertex3f(x0, h00, z0);
            colorByHeight(h10, isShadowed[y][x+1]);   glVertex3f(x1, h10, z0);
            colorByHeight(h11, isShadowed[y+1][x+1]); glVertex3f(x1, h11, z1);

            glNormal3f(nx, ny, nz);
            colorByHeight(h00, isShadowed[y][x]);     glVertex3f(x0, h00, z0);
            colorByHeight(h11, isShadowed[y+1][x+1]); glVertex3f(x1, h11, z1);
            colorByHeight(h01, isShadowed[y+1][x]);   glVertex3f(x0, h01, z1);
        }
    }
    glEnd();
}

// ============================================================
//  ВОДА (полупрозрачная плоскость)
// ============================================================
void drawWater() {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    glColor4f(0.1f, 0.35f, 0.75f, 0.55f);
    float s = (SIZE - 1) * SCALE;

    glBegin(GL_QUADS);
    glNormal3f(0, 1, 0);
    glVertex3f(0, WATER_LEVEL, 0);
    glVertex3f(s, WATER_LEVEL, 0);
    glVertex3f(s, WATER_LEVEL, s);
    glVertex3f(0, WATER_LEVEL, s);
    glEnd();

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

// ============================================================
//  СВЕТ
// ============================================================
void setupLights() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    GLfloat sunPos[]     = { sunDirX * 100.0f, sunDirY * 100.0f, sunDirZ * 100.0f, 0.0f };
    GLfloat sunDiffuse[] = { 1.0f, 1.0f, 0.95f, 1.0f };
    GLfloat sunAmbient[] = { 0.35f, 0.35f, 0.4f, 1.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, sunPos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  sunDiffuse);
    glLightfv(GL_LIGHT0, GL_AMBIENT,  sunAmbient);
}

// ============================================================
//  ТУМАН
// ============================================================
void setupFog() {
    GLfloat fogColor[] = { 0.6f, 0.7f, 0.85f, 1.0f };
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_EXP2);
    glFogf(GL_FOG_DENSITY, 0.010f);
    glFogfv(GL_FOG_COLOR, fogColor);
    glClearColor(0.6f, 0.7f, 0.85f, 1.0f);
}

// ============================================================
//  ИНИЦИАЛИЗАЦИЯ
// ============================================================
void init() {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_NORMALIZE);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0, 800.0/600.0, 0.5, 500.0);
    glMatrixMode(GL_MODELVIEW);

    generateTerrain();
    computeShadows();
    placeTrees();

    camX = (SIZE-1) * SCALE / 2.0f;
    camY = 35.0f;
    camZ = (SIZE-1) * SCALE / 2.0f;

    setupLights();
    setupFog();
}

// ============================================================
//  НАПРАВЛЕНИЕ ВЗГЛЯДА
// ============================================================
void getDirection(float& dx, float& dy, float& dz) {
    float ry = yaw   * M_PI / 180.0f;
    float rp = pitch * M_PI / 180.0f;
    dx = cosf(rp) * cosf(ry);
    dy = sinf(rp);
    dz = cosf(rp) * sinf(ry);
}

// ============================================================
//  ОТОБРАЖЕНИЕ
// ============================================================
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    float dx, dy, dz;
    getDirection(dx, dy, dz);

    gluLookAt(camX, camY, camZ,
              camX + dx, camY + dy, camZ + dz,
              0.0f, 1.0f, 0.0f);

    setupLights();

    // 1) отражение: рисуем ландшафт отражённым по плоскости воды (y = WATER_LEVEL)
    glPushMatrix();
    glTranslatef(0, 2.0f * WATER_LEVEL, 0);
    glScalef(1.0f, -1.0f, 1.0f);
    glFrontFace(GL_CW);   // отражение меняет ориентацию
    drawTerrain();
    glFrontFace(GL_CCW);
    glPopMatrix();

    // 2) полупрозрачная вода сверху — перекрывает отражение
    drawWater();

    // 3) сам ландшафт
    drawTerrain();

    // 4) деревья
    for (int i = 0; i < TREE_COUNT; i++)
        drawSpruce(trees[i].x, trees[i].y, trees[i].z, trees[i].h);

    glutSwapBuffers();
}

// ============================================================
//  УПРАВЛЕНИЕ
// ============================================================
void specialKeys(int key, int, int) {
    float dx, dy, dz;
    getDirection(dx, dy, dz);
    float sx = dz, sz = -dx;
    float slen = sqrtf(sx*sx + sz*sz);
    if (slen > 0.0001f) { sx /= slen; sz /= slen; }

    switch (key) {
        case GLUT_KEY_UP:        camX += dx*MOVE_STEP; camY += dy*MOVE_STEP; camZ += dz*MOVE_STEP; break;
        case GLUT_KEY_DOWN:      camX -= dx*MOVE_STEP; camY -= dy*MOVE_STEP; camZ -= dz*MOVE_STEP; break;
        case GLUT_KEY_LEFT:      camX -= sx*MOVE_STEP; camZ -= sz*MOVE_STEP; break;
        case GLUT_KEY_RIGHT:     camX += sx*MOVE_STEP; camZ += sz*MOVE_STEP; break;
        case GLUT_KEY_PAGE_UP:   camY += MOVE_STEP; break;
        case GLUT_KEY_PAGE_DOWN: camY -= MOVE_STEP; break;
    }
    glutPostRedisplay();
}

int lastMouseX = -1, lastMouseY = -1;
void mouseMotion(int x, int y) {
    if (lastMouseX < 0) { lastMouseX = x; lastMouseY = y; return; }
    float dx = (float)(x - lastMouseX);
    float dy = (float)(y - lastMouseY);
    lastMouseX = x; lastMouseY = y;
    yaw   += dx * 0.3f;
    pitch -= dy * 0.3f;
    if (pitch >  89.0f) pitch =  89.0f;
    if (pitch < -89.0f) pitch = -89.0f;
    glutPostRedisplay();
}

void mouseButton(int button, int state, int, int) {
    if (state != GLUT_DOWN) return;
    float dx, dy, dz;
    getDirection(dx, dy, dz);
    if (button == GLUT_LEFT_BUTTON) {
        camX += dx*MOVE_STEP*3; camY += dy*MOVE_STEP*3; camZ += dz*MOVE_STEP*3;
    } else if (button == GLUT_RIGHT_BUTTON) {
        camX -= dx*MOVE_STEP*3; camY -= dy*MOVE_STEP*3; camZ -= dz*MOVE_STEP*3;
    }
    glutPostRedisplay();
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(60.0, (double)w / h, 0.5, 500.0);
    glMatrixMode(GL_MODELVIEW);
}

// ============================================================
//  MAIN
// ============================================================
int main(int argc, char** argv) {
    srand(12345);

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(900, 650);
    glutCreateWindow("Landscape — LB4");

    init();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutSpecialFunc(specialKeys);
    glutMouseFunc(mouseButton);
    glutMotionFunc(mouseMotion);
    glutMainLoop();
    return 0;
}