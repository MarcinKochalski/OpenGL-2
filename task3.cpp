#include <GL/glew.h>
#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <cstdio>

static const float PI = 3.14159265f;
static const int SLICES = 64;

enum Shape { PROSTOPADLOSCIAN, OSTOSLUP, CYLINDER, STOZEK };
Shape currentShape = PROSTOPADLOSCIAN;

float a=0.6f, b=0.4f, c=0.8f;
float ost_h=0.8f, ost_d=0.6f;
float cyl_h=0.8f, cyl_r=0.3f;
float stozek_h=0.8f, stozek_r=0.3f;

float rotMatrix[16];
bool spinning=false;

bool  mouseDown  = false;
int   lastMouseX = 0, lastMouseY = 0;
float camDist    = 2.5f;

GLuint prog, vao, vbo;
GLint locMVP, locColor, locNorm;
std::vector<float> meshData;
int vertCount=0;

const char* vertSrc = R"(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
uniform mat4 uMVP;
uniform mat3 uNorm;
out vec3 vNorm;
void main() {
    vNorm = uNorm * aNorm;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

const char* fragSrc = R"(
#version 330 core
in vec3 vNorm;
uniform vec3 uColor;
out vec4 FragColor;
void main() {
    vec3 light = normalize(vec3(1.5, 2.0, 2.0));
    float diff = max(dot(normalize(vNorm), light), 0.0);
    FragColor = vec4(uColor * (0.3 + 0.7*diff), 1.0);
}
)";

void pushVert(float x, float y, float z, float nx, float ny, float nz) {
    meshData.push_back(x);  meshData.push_back(y);  meshData.push_back(z);
    meshData.push_back(nx); meshData.push_back(ny); meshData.push_back(nz);
}

void pushTri(
    float x0,float y0,float z0,
    float x1,float y1,float z1,
    float x2,float y2,float z2,
    float nx,float ny,float nz)
{
    pushVert(x0,y0,z0,nx,ny,nz);
    pushVert(x1,y1,z1,nx,ny,nz);
    pushVert(x2,y2,z2,nx,ny,nz);
}

void pushQuad(
    float x0,float y0,float z0,
    float x1,float y1,float z1,
    float x2,float y2,float z2,
    float x3,float y3,float z3,
    float nx,float ny,float nz)
{
    pushTri(x0,y0,z0, x1,y1,z1, x2,y2,z2, nx,ny,nz);
    pushTri(x0,y0,z0, x2,y2,z2, x3,y3,z3, nx,ny,nz);
}

void buildProstopadloscian(float a, float b, float c) {
    float hx=a/2, hy=b/2, hz=c/2;
    float V[8][3] = {
        {-hx,-hy,-hz},{hx,-hy,-hz},{hx,-hy,hz},{-hx,-hy,hz},
        {-hx, hy,-hz},{hx, hy,-hz},{hx, hy,hz},{-hx, hy,hz}
    };
    int F[6][4] = {
        {0,3,2,1},{4,5,6,7},
        {0,1,5,4},{3,2,6,7},
        {0,4,7,3},{1,2,6,5}
    };
    float N[6][3] = {
        {0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}
    };
    for (int f=0; f<6; f++)
        pushQuad(
            V[F[f][0]][0],V[F[f][0]][1],V[F[f][0]][2],
            V[F[f][1]][0],V[F[f][1]][1],V[F[f][1]][2],
            V[F[f][2]][0],V[F[f][2]][1],V[F[f][2]][2],
            V[F[f][3]][0],V[F[f][3]][1],V[F[f][3]][2],
            N[f][0],N[f][1],N[f][2]);
}

void buildOstoslup(float h, float d) {
    float R=d/sqrtf(3.f), y0=-h/2, y1=h/2;
    float bx[3], bz[3];
    for (int i=0; i<3; i++) {
        float ang=PI/2+i*2*PI/3;
        bx[i]=R*cosf(ang); bz[i]=R*sinf(ang);
    }
    for (int i=0; i<3; i++) {
        int j=(i+1)%3;
        pushTri(0,y0,0, bx[i],y0,bz[i], bx[j],y0,bz[j], 0,-1,0);
    }
    for (int i=0; i<3; i++) {
        int j=(i+1)%3;
        float ax=bx[j]-bx[i], az=bz[j]-bz[i];
        float ex=-bx[i], ey=y1-y0, ez=-bz[i];
        float nx=-az*ey, ny=az*ex-ax*ez, nz=ax*ey;
        float len=sqrtf(nx*nx+ny*ny+nz*nz);
        pushTri(bx[i],y0,bz[i], bx[j],y0,bz[j], 0,y1,0, nx/len,ny/len,nz/len);
    }
}

void buildCylinder(float h, float r) {
    float y0=-h/2, y1=h/2, step=2*PI/SLICES;
    for (int i=0; i<SLICES; i++) {
        float a0=i*step, a1=(i+1)*step;
        float cx0=cosf(a0),cz0=sinf(a0),cx1=cosf(a1),cz1=sinf(a1);
        pushQuad(r*cx0,y0,r*cz0, r*cx1,y0,r*cz1, r*cx1,y1,r*cz1, r*cx0,y1,r*cz0, cx0,0,cz0);
        pushTri(0,y0,0, r*cx1,y0,r*cz1, r*cx0,y0,r*cz0, 0,-1,0);
        pushTri(0,y1,0, r*cx0,y1,r*cz0, r*cx1,y1,r*cz1, 0, 1,0);
    }
}

void buildStozek(float h, float r) {
    float y0=-h/2, y1=h/2, step=2*PI/SLICES;
    float sl=sqrtf(r*r+h*h);
    for (int i=0; i<SLICES; i++) {
        float a0=i*step, a1=(i+1)*step;
        float cx0=cosf(a0),cz0=sinf(a0),cx1=cosf(a1),cz1=sinf(a1);
        pushTri(0,y1,0, r*cx0,y0,r*cz0, r*cx1,y0,r*cz1, h*cx0/sl,r/sl,h*cz0/sl);
        pushTri(0,y0,0, r*cx1,y0,r*cz1, r*cx0,y0,r*cz0, 0,-1,0);
    }
}

void rebuildMesh() {
    meshData.clear();
    switch (currentShape) {
        case PROSTOPADLOSCIAN: buildProstopadloscian(a,b,c);           break;
        case OSTOSLUP:         buildOstoslup(ost_h,ost_d);             break;
        case CYLINDER:         buildCylinder(cyl_h,cyl_r);             break;
        case STOZEK:           buildStozek(stozek_h,stozek_r);         break;
    }
    vertCount = meshData.size()/6;
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, meshData.size()*sizeof(float), meshData.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6*sizeof(float), (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

GLuint buildProg(const char* vs, const char* fs) {
    auto compile = [](GLenum t, const char* s) {
        GLuint sh=glCreateShader(t);
        glShaderSource(sh,1,&s,nullptr);
        glCompileShader(sh);
        return sh;
    };
    GLuint p=glCreateProgram();
    GLuint v=compile(GL_VERTEX_SHADER,vs);
    GLuint f=compile(GL_FRAGMENT_SHADER,fs);
    glAttachShader(p,v); glAttachShader(p,f);
    glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

void identityMatrix(float M[16]) { for(int i=0;i<16;i++) M[i]=(i%5==0)?1:0; }

void multMat(float* out, const float* A, const float* B) {
    float tmp[16]={};
    for (int c=0;c<4;c++) for (int r=0;r<4;r++) for (int k=0;k<4;k++)
        tmp[c*4+r]+=A[k*4+r]*B[c*4+k];
    for (int i=0;i<16;i++) out[i]=tmp[i];
}

void applyRotX(float M[16], float theta) {
    float c=cosf(theta), s=sinf(theta);
    float R[16]={1,0,0,0, 0,c,s,0, 0,-s,c,0, 0,0,0,1};
    float tmp[16]; multMat(tmp,R,M); for(int i=0;i<16;i++) M[i]=tmp[i];
}
void applyRotY(float M[16], float theta) {
    float c=cosf(theta), s=sinf(theta);
    float R[16]={c,0,-s,0, 0,1,0,0, s,0,c,0, 0,0,0,1};
    float tmp[16]; multMat(tmp,R,M); for(int i=0;i<16;i++) M[i]=tmp[i];
}
void applyRotZ(float M[16], float theta) {
    float c=cosf(theta), s=sinf(theta);
    float R[16]={c,s,0,0, -s,c,0,0, 0,0,1,0, 0,0,0,1};
    float tmp[16]; multMat(tmp,R,M); for(int i=0;i<16;i++) M[i]=tmp[i];
}

void perspective(float* M, float fovy, float aspect, float zn, float zf) {
    identityMatrix(M);
    float f=1.f/tanf(fovy/2);
    M[0]=f/aspect; M[5]=f;
    M[10]=(zf+zn)/(zn-zf); M[14]=(2*zf*zn)/(zn-zf);
    M[11]=-1; M[15]=0;
}

float meshColors[][3] = {
    {0.8f,0.2f,0.2f},{0.8f,0.6f,0.2f},
    {0.2f,0.7f,0.3f},{0.2f,0.4f,0.9f}
};

void display() {
    int W=glutGet(GLUT_WINDOW_WIDTH), H=glutGet(GLUT_WINDOW_HEIGHT);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

    float trans[16]={1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,-camDist,1};
    float proj[16];
    perspective(proj, 45*PI/180, (float)W/H, 0.01f, 100.f);

    float mv[16]; multMat(mv, trans, rotMatrix);
    float mvp[16]; multMat(mvp, proj, mv);

    float norm[9] = {
        rotMatrix[0],rotMatrix[1],rotMatrix[2],
        rotMatrix[4],rotMatrix[5],rotMatrix[6],
        rotMatrix[8],rotMatrix[9],rotMatrix[10]
    };

    float* col = meshColors[currentShape];

    glUseProgram(prog);
    glUniformMatrix4fv(locMVP, 1, GL_FALSE, mvp);
    glUniformMatrix3fv(locNorm, 1, GL_FALSE, norm);
    glUniform3f(locColor, col[0], col[1], col[2]);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, vertCount);
    glBindVertexArray(0);

    glutSwapBuffers();
}

void update(int) {
    if (spinning) {
        applyRotX(rotMatrix, 0.5f*PI/180.f);
        applyRotY(rotMatrix, 0.8f*PI/180.f);
        applyRotZ(rotMatrix, 0.3f*PI/180.f);
        glutPostRedisplay();
    }
    glutTimerFunc(16, update, 0);
}

void reshape(int w, int h) { glViewport(0,0,w,h); }

void keyboard(unsigned char key, int, int) {
    switch(key) {
        case '1': currentShape=PROSTOPADLOSCIAN; rebuildMesh(); break;
        case '2': currentShape=OSTOSLUP;         rebuildMesh(); break;
        case '3': currentShape=CYLINDER;         rebuildMesh(); break;
        case '4': currentShape=STOZEK;           rebuildMesh(); break;
        case 27:  exit(0);
        default:  spinning=!spinning;            break;
    }
    glutPostRedisplay();
}

void mouseButton(int button, int state, int x, int y) {
    if (button == GLUT_LEFT_BUTTON) {
        if (state == GLUT_DOWN) {
            mouseDown  = true;
            lastMouseX = x;
            lastMouseY = y;
            spinning   = false;
        } else {
            mouseDown = false;
        }
    }

    if (button == 3) {
        camDist -= 0.15f;
        if (camDist < 0.5f) camDist = 0.5f;
        glutPostRedisplay();
    } else if (button == 4) {
        camDist += 0.15f;
        if (camDist > 20.f) camDist = 20.f;
        glutPostRedisplay();
    }
}

void mouseMotion(int x, int y) {
    if (!mouseDown) return;

    int dx = x - lastMouseX;
    int dy = y - lastMouseY;
    lastMouseX = x;
    lastMouseY = y;

    float sensitivity = 0.4f * PI / 180.f;

    applyRotY(rotMatrix,  dx * sensitivity);
    applyRotX(rotMatrix,  dy * sensitivity);

    glutPostRedisplay();
}

int main(int argc, char** argv) {
    glutInit(&argc,argv);
    glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGB|GLUT_DEPTH);
    glutInitWindowSize(700,600);
    glutCreateWindow("");

    glewExperimental=GL_TRUE;
    glewInit();

    prog     = buildProg(vertSrc, fragSrc);
    locMVP   = glGetUniformLocation(prog, "uMVP");
    locColor = glGetUniformLocation(prog, "uColor");
    locNorm  = glGetUniformLocation(prog, "uNorm");

    glGenVertexArrays(1,&vao);
    glGenBuffers(1,&vbo);
    identityMatrix(rotMatrix);
    rebuildMesh();

    glClearColor(0.08f,0.08f,0.12f,1.f);
    glEnable(GL_DEPTH_TEST);
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutMouseFunc(mouseButton);
    glutMotionFunc(mouseMotion);
    glutTimerFunc(16, update, 0);
    glutMainLoop();
}
