#include <GL/glew.h>
#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <string>
#include <cstdio>

static const float PI = 3.14159265f;
static const int   SLICES = 48;

const char* vertSrc = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
uniform mat4 uMVP;
uniform mat3 uNorm;
out vec3 vNorm;
out vec3 vPos;
void main() {
    vNorm = uNorm * aNorm;
    vec4 wp = uMVP * vec4(aPos, 1.0);
    vPos = wp.xyz;
    gl_Position = wp;
}
)";

const char* fragSrc = R"(
#version 330 core
in vec3 vNorm;
uniform vec3 uColor;
out vec4 FragColor;
void main() {
    vec3 light = normalize(vec3(2.0, 3.0, 3.0));
    float diff = max(dot(normalize(vNorm), light), 0.0);
    FragColor = vec4(uColor * (0.25 + 0.75 * diff), 1.0);
}
)";

GLuint gProg;
GLint  locMVP, locNorm, locColor;

void identityMatrix(float M[16]) {
    for (int i = 0; i < 16; i++) M[i] = (i % 5 == 0) ? 1.f : 0.f;
}

void multMat(float* out, const float* A, const float* B) {
    float tmp[16] = {};
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++)
            for (int k = 0; k < 4; k++)
                tmp[c*4+r] += A[k*4+r] * B[c*4+k];
    for (int i = 0; i < 16; i++) out[i] = tmp[i];
}

void makeRotX(float M[16], float th) {
    identityMatrix(M);
    float c = cosf(th), s = sinf(th);
    M[5]=c; M[9]=-s; M[6]=s; M[10]=c;
}
void makeRotY(float M[16], float th) {
    identityMatrix(M);
    float c = cosf(th), s = sinf(th);
    M[0]=c; M[8]=s; M[2]=-s; M[10]=c;
}
void makeRotZ(float M[16], float th) {
    identityMatrix(M);
    float c = cosf(th), s = sinf(th);
    M[0]=c; M[4]=-s; M[1]=s; M[5]=c;
}

void makeTrans(float M[16], float x, float y, float z) {
    identityMatrix(M);
    M[12]=x; M[13]=y; M[14]=z;
}

void makePerspective(float* M, float fovy, float aspect, float zn, float zf) {
    identityMatrix(M);
    float f = 1.f / tanf(fovy / 2.f);
    M[0]  = f / aspect;
    M[5]  = f;
    M[10] = (zf + zn) / (zn - zf);
    M[14] = (2.f * zf * zn) / (zn - zf);
    M[11] = -1.f;
    M[15] = 0.f;
}

GLuint buildProg(const char* vs, const char* fs) {
    auto compile = [](GLenum t, const char* s) {
        GLuint sh = glCreateShader(t);
        glShaderSource(sh, 1, &s, nullptr);
        glCompileShader(sh);
        return sh;
    };
    GLuint p = glCreateProgram();
    GLuint v = compile(GL_VERTEX_SHADER,   vs);
    GLuint f = compile(GL_FRAGMENT_SHADER, fs);
    glAttachShader(p, v); glAttachShader(p, f);
    glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

enum ShapeType { PROSTOPADLOSCIAN, OSTOSLUP, CYLINDER, STOZEK };

struct Solid {
    ShapeType type;
    float     color[3];
    float     pos[3];
    int       axis;
    float     angle;
    float     p1, p2, p3;
    GLuint    vao, vbo;
    int       vertCount;
};

std::vector<Solid> solids;
int selectedIndex = -1;

static float camRotX  = 20.f;
static float camRotY  = 30.f;
static float camDist  = 4.f;
static int   mouseLastX = 0, mouseLastY = 0;
static bool  mouseDown  = false;
static int   gWinW = 800, gWinH = 600;

static const int listItemH = 16;
static int listPanelX = 0, listPanelY = 0;

static const char* shapeNames[]     = { "Prostopadl.", "Ostoslup", "Cylinder",  "Stozek"  };
static const char* shapeNamesFull[] = { "Prostopadloscian", "Ostoslup", "Cylinder", "Stozek" };
static const char* axisNames[]      = { "X", "Y", "Z" };

void pushVert(std::vector<float>& d, float x,float y,float z, float nx,float ny,float nz) {
    d.push_back(x);  d.push_back(y);  d.push_back(z);
    d.push_back(nx); d.push_back(ny); d.push_back(nz);
}
void pushTri(std::vector<float>& d,
    float x0,float y0,float z0,
    float x1,float y1,float z1,
    float x2,float y2,float z2,
    float nx,float ny,float nz)
{
    pushVert(d,x0,y0,z0,nx,ny,nz);
    pushVert(d,x1,y1,z1,nx,ny,nz);
    pushVert(d,x2,y2,z2,nx,ny,nz);
}
void pushQuad(std::vector<float>& d,
    float x0,float y0,float z0,
    float x1,float y1,float z1,
    float x2,float y2,float z2,
    float x3,float y3,float z3,
    float nx,float ny,float nz)
{
    pushTri(d,x0,y0,z0, x1,y1,z1, x2,y2,z2, nx,ny,nz);
    pushTri(d,x0,y0,z0, x2,y2,z2, x3,y3,z3, nx,ny,nz);
}

void buildProstopadloscian(std::vector<float>& d, float a, float b, float c) {
    float hx=a/2, hy=b/2, hz=c/2;
    float V[8][3]={
        {-hx,-hy,-hz},{hx,-hy,-hz},{hx,-hy,hz},{-hx,-hy,hz},
        {-hx, hy,-hz},{hx, hy,-hz},{hx, hy,hz},{-hx, hy,hz}
    };
    int F[6][4]={{0,3,2,1},{4,5,6,7},{0,1,5,4},{3,2,6,7},{0,4,7,3},{1,2,6,5}};
    float N[6][3]={{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};
    for (int f=0; f<6; f++)
        pushQuad(d,
            V[F[f][0]][0],V[F[f][0]][1],V[F[f][0]][2],
            V[F[f][1]][0],V[F[f][1]][1],V[F[f][1]][2],
            V[F[f][2]][0],V[F[f][2]][1],V[F[f][2]][2],
            V[F[f][3]][0],V[F[f][3]][1],V[F[f][3]][2],
            N[f][0],N[f][1],N[f][2]);
}

void buildOstoslup(std::vector<float>& d, float h, float diam) {
    float R=diam/sqrtf(3.f), y0=-h/2, y1=h/2;
    float bx[3], bz[3];
    for (int i=0; i<3; i++) {
        float a=PI/2+i*2*PI/3;
        bx[i]=R*cosf(a); bz[i]=R*sinf(a);
    }
    for (int i=0; i<3; i++) {
        int j=(i+1)%3;
        pushTri(d, 0,y0,0, bx[i],y0,bz[i], bx[j],y0,bz[j], 0,-1,0);
    }
    for (int i=0; i<3; i++) {
        int j=(i+1)%3;
        float ax=bx[j]-bx[i], az=bz[j]-bz[i];
        float ex=-bx[i], ey=y1-y0, ez=-bz[i];
        float nx=-az*ey, ny=az*ex-ax*ez, nz=ax*ey;
        float len=sqrtf(nx*nx+ny*ny+nz*nz);
        pushTri(d, bx[i],y0,bz[i], bx[j],y0,bz[j], 0,y1,0, nx/len,ny/len,nz/len);
    }
}

void buildCylinder(std::vector<float>& d, float h, float r) {
    float y0=-h/2, y1=h/2, step=2*PI/SLICES;
    for (int i=0; i<SLICES; i++) {
        float a0=i*step, a1=(i+1)*step;
        float cx0=cosf(a0),cz0=sinf(a0),cx1=cosf(a1),cz1=sinf(a1);
        pushQuad(d, r*cx0,y0,r*cz0, r*cx1,y0,r*cz1, r*cx1,y1,r*cz1, r*cx0,y1,r*cz0, cx0,0,cz0);
        pushTri(d, 0,y0,0, r*cx1,y0,r*cz1, r*cx0,y0,r*cz0, 0,-1,0);
        pushTri(d, 0,y1,0, r*cx0,y1,r*cz0, r*cx1,y1,r*cz1, 0, 1,0);
    }
}

void buildStozek(std::vector<float>& d, float h, float r) {
    float y0=-h/2, y1=h/2, step=2*PI/SLICES;
    float sl=sqrtf(r*r+h*h);
    for (int i=0; i<SLICES; i++) {
        float a0=i*step, a1=(i+1)*step;
        float cx0=cosf(a0),cz0=sinf(a0),cx1=cosf(a1),cz1=sinf(a1);
        pushTri(d, 0,y1,0, r*cx0,y0,r*cz0, r*cx1,y0,r*cz1, h*cx0/sl,r/sl,h*cz0/sl);
        pushTri(d, 0,y0,0, r*cx1,y0,r*cz1, r*cx0,y0,r*cz0, 0,-1,0);
    }
}

void uploadMesh(Solid& s) {
    std::vector<float> d;
    switch (s.type) {
        case PROSTOPADLOSCIAN: buildProstopadloscian(d, s.p1, s.p2, s.p3); break;
        case OSTOSLUP:         buildOstoslup(d, s.p1, s.p2);               break;
        case CYLINDER:         buildCylinder(d, s.p1, s.p2);               break;
        case STOZEK:           buildStozek(d, s.p1, s.p2);                 break;
    }
    s.vertCount = (int)d.size() / 6;
    if (s.vao == 0) { glGenVertexArrays(1, &s.vao); glGenBuffers(1, &s.vbo); }
    glBindVertexArray(s.vao);
    glBindBuffer(GL_ARRAY_BUFFER, s.vbo);
    glBufferData(GL_ARRAY_BUFFER, d.size()*sizeof(float), d.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

void drawSolid(const Solid& s) {
    float th = s.angle * PI / 180.f;
    float rot[16];
    if      (s.axis == 0) makeRotX(rot, th);
    else if (s.axis == 1) makeRotY(rot, th);
    else                  makeRotZ(rot, th);

    float tr[16];
    makeTrans(tr, s.pos[0], s.pos[1], s.pos[2]);

    float model[16];
    multMat(model, tr, rot);

    float rotCamX[16], rotCamY[16];
    makeRotX(rotCamX, camRotX * PI / 180.f);
    makeRotY(rotCamY, camRotY * PI / 180.f);
    float camRot[16];
    multMat(camRot, rotCamX, rotCamY);

    float camTr[16];
    makeTrans(camTr, 0.f, 0.f, -camDist);
    float view[16];
    multMat(view, camTr, camRot);

    float proj[16];
    makePerspective(proj, 45.f * PI / 180.f, (float)gWinW / gWinH, 0.1f, 100.f);

    float mv[16];  multMat(mv, view, model);
    float mvp[16]; multMat(mvp, proj, mv);

    float normMat[9] = {
        mv[0],mv[1],mv[2],
        mv[4],mv[5],mv[6],
        mv[8],mv[9],mv[10]
    };

    glUseProgram(gProg);
    glUniformMatrix4fv(locMVP,  1, GL_FALSE, mvp);
    glUniformMatrix3fv(locNorm, 1, GL_FALSE, normMat);
    glUniform3f(locColor, s.color[0], s.color[1], s.color[2]);

    glBindVertexArray(s.vao);
    glDrawArrays(GL_TRIANGLES, 0, s.vertCount);
    glBindVertexArray(0);
}

struct Form {
    ShapeType type   = PROSTOPADLOSCIAN;
    float color[3]   = {0.4f, 0.6f, 1.0f};
    float pos[3]     = {0.f,  0.f,  0.f };
    int   axis       = 1;
    float angle      = 0.f;
    float p1=0.5f, p2=0.4f, p3=0.6f;
} form;

void addSolid() {
    Solid s;
    s.type      = form.type;
    s.color[0]  = form.color[0]; s.color[1] = form.color[1]; s.color[2] = form.color[2];
    s.pos[0]    = form.pos[0];   s.pos[1]   = form.pos[1];   s.pos[2]   = form.pos[2];
    s.axis      = form.axis;
    s.angle     = form.angle;
    s.p1=form.p1; s.p2=form.p2; s.p3=form.p3;
    s.vao=0; s.vbo=0; s.vertCount=0;
    uploadMesh(s);
    solids.push_back(s);
    selectedIndex = (int)solids.size() - 1;
}

void deleteSelected() {
    if (selectedIndex < 0 || selectedIndex >= (int)solids.size()) return;
    Solid& s = solids[selectedIndex];
    glDeleteVertexArrays(1, &s.vao);
    glDeleteBuffers(1, &s.vbo);
    solids.erase(solids.begin() + selectedIndex);
    if (solids.empty()) selectedIndex = -1;
    else if (selectedIndex >= (int)solids.size()) selectedIndex = (int)solids.size() - 1;
}

void drawText(int x, int y, const char* text) {
    glRasterPos2i(x, y);
    for (int i = 0; text[i]; i++)
        glutBitmapCharacter(GLUT_BITMAP_8_BY_13, text[i]);
}

int hitTestList(int mx, int my) {
    int gy = gWinH - my;
    if (mx < listPanelX || mx > listPanelX + 360) return -1;
    for (int i = 0; i < (int)solids.size(); i++) {
        int itemBottom = listPanelY + (int)solids.size() * listItemH - i * listItemH - listItemH;
        int itemTop    = itemBottom + listItemH;
        if (gy >= itemBottom && gy < itemTop) return i;
    }
    return -1;
}

void drawHUD(int winW, int winH) {
    glUseProgram(0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix(); glLoadIdentity();
    gluOrtho2D(0, winW, 0, winH);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix(); glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glColor3f(1, 1, 1);

    char buf[128];
    int x = 10, y = winH - 20, dy = 15;

    snprintf(buf, sizeof(buf), "Bryla: %s", shapeNamesFull[form.type]);
    drawText(x, y, buf); y -= dy;

    snprintf(buf, sizeof(buf), "Os: %s  Kat: %.0f", axisNames[form.axis], form.angle);
    drawText(x, y, buf); y -= dy;

    snprintf(buf, sizeof(buf), "Kolor: R%.2f G%.2f B%.2f", form.color[0], form.color[1], form.color[2]);
    drawText(x, y, buf); y -= dy;

    snprintf(buf, sizeof(buf), "Pozycja: X%.2f Y%.2f Z%.2f", form.pos[0], form.pos[1], form.pos[2]);
    drawText(x, y, buf); y -= dy;

    snprintf(buf, sizeof(buf), "Rozmiar: p1=%.2f p2=%.2f p3=%.2f", form.p1, form.p2, form.p3);
    drawText(x, y, buf); y -= dy * 2;

    drawText(x, y, "T-typ  O-os  K/k-kat  R/G/B-kolor"); y -= dy;
    drawText(x, y, "X/Y/Z-pozycja  1/2/3-rozmiar (!/@ #=+)"); y -= dy;
    drawText(x, y, "Enter-dodaj  Del-usun  Tab-nastepny  Esc-wyjdz"); y -= dy;
    drawText(x, y, "LPM+ruch-obrot kamery  Scroll-zoom");

    int listCount = (int)solids.size();
    snprintf(buf, sizeof(buf), "Bryly na scenie (%d):", listCount);
    int lx = winW - 360;
    int ly = winH - 20;
    listPanelX = lx;
    listPanelY = ly - listCount * listItemH;

    glColor3f(1, 1, 1);
    drawText(lx, ly, buf); ly -= listItemH;
    for (int i = 0; i < listCount; i++) {
        const Solid& s = solids[i];
        if (i == selectedIndex) glColor3f(1, 1, 0);
        else                    glColor3f(1, 1, 1);
        snprintf(buf, sizeof(buf), "%2d. %-12s pos(%.2f,%.2f,%.2f) p1=%.2f p2=%.2f",
            i+1, shapeNames[s.type], s.pos[0], s.pos[1], s.pos[2], s.p1, s.p2);
        drawText(lx, ly, buf);
        ly -= listItemH;
    }

    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    for (int i = 0; i < (int)solids.size(); i++)
        drawSolid(solids[i]);

    drawHUD(gWinW, gWinH);
    glutSwapBuffers();
}

void reshape(int w, int h) {
    gWinW = w; gWinH = h;
    glViewport(0, 0, w, h);
}

void keyboard(unsigned char key, int, int) {
    float step = 0.1f;
    switch (key) {
        case 't': form.type  = (ShapeType)((form.type+1)%4); break;
        case 'o': form.axis  = (form.axis+1)%3;              break;
        case 'k': form.angle += 15.f;                        break;
        case 'K': form.angle -= 15.f;                        break;
        case 'r': form.color[0] = fminf(1.f, form.color[0]+step); break;
        case 'R': form.color[0] = fmaxf(0.f, form.color[0]-step); break;
        case 'g': form.color[1] = fminf(1.f, form.color[1]+step); break;
        case 'G': form.color[1] = fmaxf(0.f, form.color[1]-step); break;
        case 'b': form.color[2] = fminf(1.f, form.color[2]+step); break;
        case 'B': form.color[2] = fmaxf(0.f, form.color[2]-step); break;
        case 'x': form.pos[0] += step; break;
        case 'X': form.pos[0] -= step; break;
        case 'y': form.pos[1] += step; break;
        case 'Y': form.pos[1] -= step; break;
        case 'z': form.pos[2] += step; break;
        case 'Z': form.pos[2] -= step; break;
        case '1': form.p1 = fmaxf(0.05f, form.p1-step); break;
        case '!': form.p1 += step;                       break;
        case '2': form.p2 = fmaxf(0.05f, form.p2-step); break;
        case '@': form.p2 += step;                       break;
        case '3': form.p3 = fmaxf(0.05f, form.p3-step); break;
        case '#': form.p3 += step;                       break;
        case '\t':
            if (!solids.empty())
                selectedIndex = (selectedIndex+1) % (int)solids.size();
            break;
        case 13:  addSolid();      break;
        case 127: case 8: deleteSelected(); break;
        case 27:  exit(0);
    }
    glutPostRedisplay();
}

void mouseButtonFull(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) {
        int hit = hitTestList(x, y);
        if (hit >= 0) { selectedIndex = hit; glutPostRedisplay(); return; }
        mouseDown = true; mouseLastX = x; mouseLastY = y;
    }
    if (button == GLUT_LEFT_BUTTON && state == GLUT_UP)
        mouseDown = false;
    if (button == 3) { camDist = fmaxf(0.5f, camDist-0.2f); glutPostRedisplay(); }
    if (button == 4) { camDist = fminf(20.f,  camDist+0.2f); glutPostRedisplay(); }
}

void mouseMotion(int x, int y) {
    if (!mouseDown) return;
    camRotY += (x - mouseLastX) * 0.4f;
    camRotX += (y - mouseLastY) * 0.4f;
    if (camRotX >  89.f) camRotX =  89.f;
    if (camRotX < -89.f) camRotX = -89.f;
    mouseLastX = x; mouseLastY = y;
    glutPostRedisplay();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGB|GLUT_DEPTH);
    glutInitWindowSize(gWinW, gWinH);
    glutCreateWindow("");

    glewExperimental = GL_TRUE;
    glewInit();

    gProg    = buildProg(vertSrc, fragSrc);
    locMVP   = glGetUniformLocation(gProg, "uMVP");
    locNorm  = glGetUniformLocation(gProg, "uNorm");
    locColor = glGetUniformLocation(gProg, "uColor");

    glEnable(GL_DEPTH_TEST);
    glClearColor(0.08f, 0.08f, 0.12f, 1.f);

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutMouseFunc(mouseButtonFull);
    glutMotionFunc(mouseMotion);

    addSolid();
    glutMainLoop();
}
