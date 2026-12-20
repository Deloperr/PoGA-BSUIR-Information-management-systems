#include <OpenGL/gl.h>
#include <OpenGL/glu.h>
#include <GLUT/glut.h>

#include <cmath>
#include <cstdio>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// ---------- Глобальные ----------
float angle = 0.0f;
float cameraRadius = 15.0f;   // внутри комнаты (полуразмер 20)

float ballX = 0.0f, ballY = 0.0f, ballZ = 0.0f;
float ballRadius = 1.5f;
float ballSpeedX = 0.5f, ballSpeedY = 0.35f, ballSpeedZ = 0.45f;

const float ROOM_HALF  = 20.0f;   // комната 40×40 по полу
const float ROOM_FLOOR = -5.0f;
const float ROOM_CEIL  =  5.0f;

const float BOX_HALF = 1.0f;
const float BOX_Y    = -4.0f;   // центр ящика по y (лежит на полу: -5 + 1)

GLuint wallTexture, boxTexture, floorTexture, roofTexture, sphereTexture;

// ---------- Загрузка текстур ----------
GLuint loadTexture(const char* filename) {
    GLuint id = 0;
    int w, h, channels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(filename, &w, &h, &channels, 0);
    if (!data) {
        printf("Error texture: %s\n", filename);
        return 0;
    }
    GLenum fmt = (channels == 4) ? GL_RGBA : GL_RGB;

    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    gluBuild2DMipmaps(GL_TEXTURE_2D, fmt, w, h, fmt, GL_UNSIGNED_BYTE, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

    stbi_image_free(data);
    printf("Loaded texture: %s (id=%d)\n", filename, id);
    return id;
}

// ---------- Свет и туман ----------
void setupLights() {
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    GLfloat light0_pos[]     = { 0.0f, 4.5f, 0.0f, 1.0f };
    GLfloat light0_diffuse[] = { 1.0f, 0.95f, 0.85f, 1.0f };
    GLfloat light0_ambient[] = { 0.25f, 0.25f, 0.25f, 1.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, light0_pos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  light0_diffuse);
    glLightfv(GL_LIGHT0, GL_AMBIENT,  light0_ambient);

    GLfloat light1_pos[]     = { 12.0f, 3.0f, 12.0f, 1.0f };
    GLfloat light1_diffuse[] = { 0.6f, 0.7f, 1.0f, 1.0f };
    GLfloat light1_ambient[] = { 0.05f, 0.05f, 0.1f, 1.0f };
    glLightfv(GL_LIGHT1, GL_POSITION, light1_pos);
    glLightfv(GL_LIGHT1, GL_DIFFUSE,  light1_diffuse);
    glLightfv(GL_LIGHT1, GL_AMBIENT,  light1_ambient);
}

void setupFog() {
    GLfloat fogColor[] = { 0.5f, 0.5f, 0.55f, 1.0f };
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogf(GL_FOG_START, 20.0f);
    glFogf(GL_FOG_END,   50.0f);
    glFogfv(GL_FOG_COLOR, fogColor);
}

void init() {
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.5f, 0.5f, 0.55f, 1.0f);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, 800.0/600.0, 1.0, 200.0);
    glMatrixMode(GL_MODELVIEW);

    glEnable(GL_TEXTURE_2D);
    glEnable(GL_NORMALIZE);

    wallTexture   = loadTexture("wall05.jpg");
    floorTexture  = loadTexture("floor06.jpg");
    roofTexture   = loadTexture("roof03.jpg");    // ПОТОЛОК
    boxTexture    = loadTexture("crate04.jpg");   // ЯЩИК
    sphereTexture = loadTexture("roof06.jpg");    // шарик

    setupLights();
    setupFog();
}

// ---------- Примитивы ----------
void drawWall(float width, float height) {
    glBindTexture(GL_TEXTURE_2D, wallTexture);
    glColor3f(1, 1, 1);
    glBegin(GL_QUADS);
    glNormal3f(0, 0, 1);
    glTexCoord2f(0, 0); glVertex3f(-width/2, -height/2, 0);
    glTexCoord2f(1, 0); glVertex3f( width/2, -height/2, 0);
    glTexCoord2f(1, 1); glVertex3f( width/2,  height/2, 0);
    glTexCoord2f(0, 1); glVertex3f(-width/2,  height/2, 0);
    glEnd();
}

void drawFloor() {
    glBindTexture(GL_TEXTURE_2D, floorTexture);
    glColor3f(1, 1, 1);
    glBegin(GL_QUADS);
    glNormal3f(0, 1, 0);
    glTexCoord2f(0, 0); glVertex3f(-ROOM_HALF, ROOM_FLOOR, -ROOM_HALF);
    glTexCoord2f(1, 0); glVertex3f( ROOM_HALF, ROOM_FLOOR, -ROOM_HALF);
    glTexCoord2f(1, 1); glVertex3f( ROOM_HALF, ROOM_FLOOR,  ROOM_HALF);
    glTexCoord2f(0, 1); glVertex3f(-ROOM_HALF, ROOM_FLOOR,  ROOM_HALF);
    glEnd();
}

void drawRoof() {
    glBindTexture(GL_TEXTURE_2D, roofTexture);
    glColor3f(1, 1, 1);
    glBegin(GL_QUADS);
    glNormal3f(0, -1, 0);
    glTexCoord2f(0, 0); glVertex3f(-ROOM_HALF, ROOM_CEIL, -ROOM_HALF);
    glTexCoord2f(1, 0); glVertex3f( ROOM_HALF, ROOM_CEIL, -ROOM_HALF);
    glTexCoord2f(1, 1); glVertex3f( ROOM_HALF, ROOM_CEIL,  ROOM_HALF);
    glTexCoord2f(0, 1); glVertex3f(-ROOM_HALF, ROOM_CEIL,  ROOM_HALF);
    glEnd();
}

void drawBox() {
    glBindTexture(GL_TEXTURE_2D, boxTexture);
    glColor3f(1, 1, 1);
    const float s = BOX_HALF;

    glBegin(GL_QUADS);
    // передняя (+z)
    glNormal3f(0, 0, 1);
    glTexCoord2f(0,0); glVertex3f(-s,-s, s);
    glTexCoord2f(1,0); glVertex3f( s,-s, s);
    glTexCoord2f(1,1); glVertex3f( s, s, s);
    glTexCoord2f(0,1); glVertex3f(-s, s, s);
    // задняя (-z)
    glNormal3f(0, 0, -1);
    glTexCoord2f(0,0); glVertex3f(-s,-s,-s);
    glTexCoord2f(1,0); glVertex3f( s,-s,-s);
    glTexCoord2f(1,1); glVertex3f( s, s,-s);
    glTexCoord2f(0,1); glVertex3f(-s, s,-s);
    // левая (-x)
    glNormal3f(-1, 0, 0);
    glTexCoord2f(0,0); glVertex3f(-s,-s,-s);
    glTexCoord2f(1,0); glVertex3f(-s,-s, s);
    glTexCoord2f(1,1); glVertex3f(-s, s, s);
    glTexCoord2f(0,1); glVertex3f(-s, s,-s);
    // правая (+x)
    glNormal3f(1, 0, 0);
    glTexCoord2f(0,0); glVertex3f(s,-s,-s);
    glTexCoord2f(1,0); glVertex3f(s,-s, s);
    glTexCoord2f(1,1); glVertex3f(s, s, s);
    glTexCoord2f(0,1); glVertex3f(s, s,-s);
    // верхняя (+y)
    glNormal3f(0, 1, 0);
    glTexCoord2f(0,0); glVertex3f(-s, s,-s);
    glTexCoord2f(1,0); glVertex3f( s, s,-s);
    glTexCoord2f(1,1); glVertex3f( s, s, s);
    glTexCoord2f(0,1); glVertex3f(-s, s, s);
    // нижняя (-y)
    glNormal3f(0, -1, 0);
    glTexCoord2f(0,0); glVertex3f(-s,-s,-s);
    glTexCoord2f(1,0); glVertex3f( s,-s,-s);
    glTexCoord2f(1,1); glVertex3f( s,-s, s);
    glTexCoord2f(0,1); glVertex3f(-s,-s, s);
    glEnd();
}

void drawSphere(float radius) {
    glBindTexture(GL_TEXTURE_2D, sphereTexture);
    GLUquadric* q = gluNewQuadric();
    gluQuadricTexture(q, GL_TRUE);
    gluQuadricNormals(q, GLU_SMOOTH);
    gluSphere(q, radius, 24, 24);
    gluDeleteQuadric(q);
}

// ---------- Комната ----------
void drawRoom() {
    drawFloor();
    drawRoof();

    float wallH = ROOM_CEIL - ROOM_FLOOR;  // высота стены

    // задняя (z = -ROOM_HALF)
    glPushMatrix(); glTranslatef(0, 0, -ROOM_HALF); drawWall(2*ROOM_HALF, wallH); glPopMatrix();
    // передняя (z = +ROOM_HALF)
    glPushMatrix(); glTranslatef(0, 0, ROOM_HALF); glRotatef(180, 0, 1, 0); drawWall(2*ROOM_HALF, wallH); glPopMatrix();
    // левая (x = -ROOM_HALF)
    glPushMatrix(); glTranslatef(-ROOM_HALF, 0, 0); glRotatef(90, 0, 1, 0); drawWall(2*ROOM_HALF, wallH); glPopMatrix();
    // правая (x = +ROOM_HALF)
    glPushMatrix(); glTranslatef(ROOM_HALF, 0, 0); glRotatef(-90, 0, 1, 0); drawWall(2*ROOM_HALF, wallH); glPopMatrix();
}

// ---------- Физика ----------
void updateBall() {
    ballX += ballSpeedX;
    ballY += ballSpeedY;
    ballZ += ballSpeedZ;

    // стены (x и z)
    if (ballX + ballRadius >  ROOM_HALF || ballX - ballRadius < -ROOM_HALF) ballSpeedX = -ballSpeedX;
    if (ballZ + ballRadius >  ROOM_HALF || ballZ - ballRadius < -ROOM_HALF) ballSpeedZ = -ballSpeedZ;
    // пол и потолок (y)
    if (ballY + ballRadius > ROOM_CEIL  || ballY - ballRadius < ROOM_FLOOR) ballSpeedY = -ballSpeedY;

    // ящик (AABB)
    float dx = ballX;
    float dy = ballY - BOX_Y;
    float dz = ballZ;
    if (fabs(dx) < BOX_HALF + ballRadius &&
        fabs(dy) < BOX_HALF + ballRadius &&
        fabs(dz) < BOX_HALF + ballRadius) {
        float px = BOX_HALF + ballRadius - fabs(dx);
        float py = BOX_HALF + ballRadius - fabs(dy);
        float pz = BOX_HALF + ballRadius - fabs(dz);
        if (px < py && px < pz) ballSpeedX = -ballSpeedX;
        else if (py < pz)        ballSpeedY = -ballSpeedY;
        else                     ballSpeedZ = -ballSpeedZ;
    }
}

// ---------- Отображение ----------
void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glLoadIdentity();

    // камера вращается вокруг ящика, смотрит на него
    float camX = cameraRadius * sinf(angle);
    float camZ = cameraRadius * cosf(angle);
    float camY = BOX_Y + 3.0f;   // чуть выше центра ящика

    gluLookAt(camX, camY, camZ,
              0.0, BOX_Y, 0.0,
              0.0, 1.0, 0.0);

    setupLights();
    drawRoom();

    // ящик
    glPushMatrix();
    glTranslatef(0.0f, BOX_Y, 0.0f);
    drawBox();
    glPopMatrix();

    // полупрозрачный шарик
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glColor4f(1.0f, 1.0f, 1.0f, 0.55f);
    glPushMatrix();
    glTranslatef(ballX, ballY, ballZ);
    drawSphere(ballRadius);
    glPopMatrix();
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    glutSwapBuffers();
}

void idle() {
    updateBall();
    glutPostRedisplay();
}

void specialKeys(int key, int, int) {
    if (key == GLUT_KEY_LEFT)  angle -= 0.05f;
    if (key == GLUT_KEY_RIGHT) angle += 0.05f;
    glutPostRedisplay();
}

void reshape(int w, int h) {
    if (h == 0) h = 1;
    glViewport(0, 0, w, h);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspective(45.0, (double)w / h, 1.0, 200.0);
    glMatrixMode(GL_MODELVIEW);
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(800, 600);
    glutCreateWindow("Room");

    init();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutSpecialFunc(specialKeys);
    glutIdleFunc(idle);
    glutMainLoop();
    return 0;
}