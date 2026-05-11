#include <GL/glew.h>
#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <cstdio>

static const float PI = 3.14159265f;

struct Tri { float v[3][3]; };

static void normalize3(float v[3]) {
    float l = sqrtf(v[0]*v[0] + v[1]*v[1] + v[2]*v[2]);
    if (l > 0) { v[0]/=l; v[1]/=l; v[2]/=l; }
}

static void mid(const float a[3], const float b[3], float out[3]) {
    out[0] = (a[0]+b[0])*.5f;
    out[1] = (a[1]+b[1])*.5f;
    out[2] = (a[2]+b[2])*.5f;
    normalize3(out);
}

std::vector<Tri> buildSphere(int q) {
    float O[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
    int   F[8][3] = {{0,2,4},{2,1,4},{1,3,4},{3,0,4},{2,0,5},{1,2,5},{3,1,5},{0,3,5}};
    std::vector<Tri> tris;
    for (int i=0; i<8; i++) {
        Tri t;
        for (int k=0; k<3; k++)
            for (int j=0; j<3; j++)
                t.v[k][j] = O[F[i][k]][j];
        tris.push_back(t);
    }
    for (int s=0; s<q; s++) {
        std::vector<Tri> next;
        next.reserve(tris.size()*4);
        for (auto& t : tris) {
            float m01[3], m12[3], m20[3];
            mid(t.v[0], t.v[1], m01);
            mid(t.v[1], t.v[2], m12);
            mid(t.v[2], t.v[0], m20);
            auto cp = [](float dst[3], const float src[3]) {
                dst[0]=src[0]; dst[1]=src[1]; dst[2]=src[2];
            };
            Tri t0,t1,t2,t3;
            cp(t0.v[0],t.v[0]); cp(t0.v[1],m01);    cp(t0.v[2],m20);
            cp(t1.v[0],m01);    cp(t1.v[1],t.v[1]); cp(t1.v[2],m12);
            cp(t2.v[0],m20);    cp(t2.v[1],m12);    cp(t2.v[2],t.v[2]);
            cp(t3.v[0],m01);    cp(t3.v[1],m12);    cp(t3.v[2],m20);
            next.push_back(t0); next.push_back(t1);
            next.push_back(t2); next.push_back(t3);
        }
        tris = std::move(next);
    }
    return tris;
}

static void colorByNormal(float nx, float ny, float nz, float out[3]) {
    float t = (ny + 1.f) * .5f;
    float r, g, b;
    if      (t < 0.25f) { float x=t/0.25f;       r=0.f; g=x;    b=1.f;     }
    else if (t < 0.5f)  { float x=(t-.25f)/.25f; r=0.f; g=1.f;  b=1.f-x;  }
    else if (t < 0.75f) { float x=(t-.5f)/.25f;  r=x;   g=1.f;  b=0.f;    }
    else                { float x=(t-.75f)/.25f;  r=1.f; g=1.f-x; b=0.f;   }
    out[0] = 0.15f + r * 0.85f;
    out[1] = 0.15f + g * 0.85f;
    out[2] = 0.15f + b * 0.85f;
    (void)nx; (void)nz;
}

const char* vertSrc = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec3 aColor;
uniform mat4 uMVP;
uniform mat3 uNorm;
out vec3 vNorm;
out vec3 vColor;
void main() {
    vNorm  = uNorm * aNorm;
    vColor = aColor;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

const char* fragSrc = R"(
#version 330 core
in vec3 vNorm;
in vec3 vColor;
out vec4 FragColor;
void main() {
    vec3 light = normalize(vec3(3.0, 4.0, 3.0));
    float diff = max(dot(normalize(vNorm), light), 0.0);
    FragColor = vec4(vColor * (0.25 + 0.75 * diff), 1.0);
}
)";

GLuint gProg;
GLint  locMVP, locNorm;
GLuint gVao, gVbo;
int    gVertCount = 0;

void identityMatrix(float M[16]) {
    for (int i=0; i<16; i++) M[i] = (i%5==0) ? 1.f : 0.f;
}

void multMat(float* out, const float* A, const float* B) {
    float tmp[16] = {};
    for (int c=0; c<4; c++)
        for (int r=0; r<4; r++)
            for (int k=0; k<4; k++)
                tmp[c*4+r] += A[k*4+r] * B[c*4+k];
    for (int i=0; i<16; i++) out[i] = tmp[i];
}

void makeRotX(float M[16], float th) {
    identityMatrix(M);
    float c=cosf(th), s=sinf(th);
    M[5]=c; M[9]=-s; M[6]=s; M[10]=c;
}
void makeRotY(float M[16], float th) {
    identityMatrix(M);
    float c=cosf(th), s=sinf(th);
    M[0]=c; M[8]=s; M[2]=-s; M[10]=c;
}
void makeTrans(float M[16], float x, float y, float z) {
    identityMatrix(M);
    M[12]=x; M[13]=y; M[14]=z;
}
void makePerspective(float* M, float fovy, float aspect, float zn, float zf) {
    identityMatrix(M);
    float f = 1.f / tanf(fovy * .5f);
    M[0]  = f / aspect;
    M[5]  = f;
    M[10] = (zf+zn) / (zn-zf);
    M[14] = (2.f*zf*zn) / (zn-zf);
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

float radius  = 1.0f;
int   quality = 3;
float rotY    = 0.f;

float camRotX  = 20.f;
float camRotY  =  0.f;
float camDist  = 3.5f;
int   mouseLastX = 0, mouseLastY = 0;
bool  mouseDown  = false;

int gWinW = 700, gWinH = 600;

std::vector<Tri> sphereTris;

void uploadSphere() {
    std::vector<float> data;
    data.reserve(sphereTris.size() * 3 * 9);
    for (auto& t : sphereTris) {
        for (int k=0; k<3; k++) {
            float col[3];
            colorByNormal(t.v[k][0], t.v[k][1], t.v[k][2], col);
            data.push_back(t.v[k][0] * radius);
            data.push_back(t.v[k][1] * radius);
            data.push_back(t.v[k][2] * radius);
            data.push_back(t.v[k][0]);
            data.push_back(t.v[k][1]);
            data.push_back(t.v[k][2]);
            data.push_back(col[0]);
            data.push_back(col[1]);
            data.push_back(col[2]);
        }
    }
    gVertCount = (int)sphereTris.size() * 3;

    glBindVertexArray(gVao);
    glBindBuffer(GL_ARRAY_BUFFER, gVbo);
    glBufferData(GL_ARRAY_BUFFER, data.size()*sizeof(float), data.data(), GL_DYNAMIC_DRAW);

    const int stride = 9 * sizeof(float);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3*sizeof(float)));
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, (void*)(6*sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
}

void rebuild() {
    sphereTris = buildSphere(quality);
    uploadSphere();
}

void drawText(int x, int y, const char* text) {
    glRasterPos2i(x, y);
    for (int i = 0; text[i]; i++)
        glutBitmapCharacter(GLUT_BITMAP_8_BY_13, text[i]);
}

void drawHUD() {
    glUseProgram(0);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix(); glLoadIdentity();
    gluOrtho2D(0, gWinW, 0, gWinH);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix(); glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glColor3f(1, 1, 1);

    char buf[64];
    int x = 10, y = gWinH - 20, dy = 15;

    snprintf(buf, sizeof(buf), "Promien: %.2f", radius);
    drawText(x, y, buf); y -= dy;

    snprintf(buf, sizeof(buf), "Jakosc: %d  (%d trojkatow)", quality, (int)sphereTris.size());
    drawText(x, y, buf); y -= dy;

    snprintf(buf, sizeof(buf), "Zoom: %.1f", camDist);
    drawText(x, y, buf); y -= dy * 2;

    drawText(x, y, "r/R - promien +/-"); y -= dy;
    drawText(x, y, "q/Q - jakosc +/-"); y -= dy;
    drawText(x, y, "Scroll - zoom"); y -= dy;
    drawText(x, y, "LPM+ruch - obrot kamery"); y -= dy;
    drawText(x, y, "Esc - wyjdz");

    glEnable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);  glPopMatrix();
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    float rx[16], ry[16], tr[16], view[16], tmp[16];
    makeRotX(rx, camRotX * PI / 180.f);
    makeRotY(ry, camRotY * PI / 180.f);
    makeTrans(tr, 0.f, 0.f, -camDist);
    multMat(tmp, rx, ry);
    multMat(view, tr, tmp);

    float proj[16];
    makePerspective(proj, 45.f * PI / 180.f, (float)gWinW / gWinH, 0.01f, 100.f);

    float mvp[16];
    multMat(mvp, proj, view);

    float normMat[9] = {
        view[0],view[1],view[2],
        view[4],view[5],view[6],
        view[8],view[9],view[10]
    };

    glUseProgram(gProg);
    glUniformMatrix4fv(locMVP,  1, GL_FALSE, mvp);
    glUniformMatrix3fv(locNorm, 1, GL_FALSE, normMat);

    glBindVertexArray(gVao);
    glDrawArrays(GL_TRIANGLES, 0, gVertCount);
    glBindVertexArray(0);

    drawHUD();
    glutSwapBuffers();
}

void timer(int) {
    rotY += 0.5f;
    if (rotY > 360.f) rotY -= 360.f;
    camRotY = rotY;
    glutPostRedisplay();
    glutTimerFunc(16, timer, 0);
}

void reshape(int w, int h) {
    gWinW = w; gWinH = h;
    glViewport(0, 0, w, h);
}

void keyboard(unsigned char key, int, int) {
    switch (key) {
        case 'r': radius = fminf(5.f,   radius+0.05f); uploadSphere(); break;
        case 'R': radius = fmaxf(0.05f, radius-0.05f); uploadSphere(); break;
        case 'q': if (quality < 6) { quality++; rebuild(); } break;
        case 'Q': if (quality > 0) { quality--; rebuild(); } break;
        case 27:  exit(0);
    }
    glutPostRedisplay();
}

void mouseFunc(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        mouseDown = (state == GLUT_DOWN);
        mouseLastX = x; mouseLastY = y;
    }
    if (button == 3) { camDist = fmaxf(0.5f, camDist-0.2f); glutPostRedisplay(); }
    if (button == 4) { camDist = fminf(20.f, camDist+0.2f); glutPostRedisplay(); }
}

void motionFunc(int x, int y) {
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
    glutInitWindowSize(700, 600);
    glutCreateWindow("");

    glewExperimental = GL_TRUE;
    glewInit();

    gProg   = buildProg(vertSrc, fragSrc);
    locMVP  = glGetUniformLocation(gProg, "uMVP");
    locNorm = glGetUniformLocation(gProg, "uNorm");

    glGenVertexArrays(1, &gVao);
    glGenBuffers(1, &gVbo);

    glEnable(GL_DEPTH_TEST);
    glClearColor(0.07f, 0.07f, 0.10f, 1.f);

    rebuild();

    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutMouseFunc(mouseFunc);
    glutMotionFunc(motionFunc);
    glutTimerFunc(16, timer, 0);
    glutMainLoop();
}
