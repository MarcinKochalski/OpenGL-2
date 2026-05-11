#include <GL/glew.h>
#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <cstdio>

static const float PI = 3.14159265f;
static const int SLICES = 48;

enum Shape { PROSTOPADLOSCIAN, OSTOSLUP, CYLINDER, STOZEK };
Shape currentShape = PROSTOPADLOSCIAN;

float a=0.6f, b=0.4f, c=0.8f;
float ost_h=0.8f, ost_d=0.6f;
float cyl_h=0.8f, cyl_r=0.3f;
float stozek_h=0.8f, stozek_r=0.3f;

float rotX=20.f, rotY=30.f;
int lastMX, lastMY;
bool dragging=false;
int selectedParam=0;

GLuint prog;
GLuint vao[2], vbo[2];
GLint locMVP, locColor, locNormalMatrix;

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
    vec3 col = uColor * (0.3 + 0.7 * diff);
    FragColor = vec4(col, 1.0);
}
)";

struct Vertex { float x,y,z, nx,ny,nz; };

void pushQuad(std::vector<Vertex>& v,
    float x0,float y0,float z0,
    float x1,float y1,float z1,
    float x2,float y2,float z2,
    float x3,float y3,float z3,
    float nx,float ny,float nz)
{
    Vertex a={x0,y0,z0,nx,ny,nz}, b={x1,y1,z1,nx,ny,nz};
    Vertex c2={x2,y2,z2,nx,ny,nz}, d={x3,y3,z3,nx,ny,nz};
    v.push_back(a); v.push_back(b); v.push_back(c2);
    v.push_back(a); v.push_back(c2); v.push_back(d);
}

std::vector<Vertex> buildProstopadloscian(float a, float b, float c) {
    float hx=a/2, hy=b/2, hz=c/2;
    std::vector<Vertex> v;
    pushQuad(v, -hx,-hy,-hz, hx,-hy,-hz, hx,-hy,hz, -hx,-hy,hz,  0,-1,0);
    pushQuad(v, -hx, hy,-hz,-hx, hy,hz,  hx, hy,hz,  hx, hy,-hz, 0, 1,0);
    pushQuad(v, -hx,-hy,-hz,-hx, hy,-hz, hx, hy,-hz, hx,-hy,-hz, 0,0,-1);
    pushQuad(v,  hx,-hy, hz, hx, hy,hz, -hx, hy,hz, -hx,-hy,hz,  0,0, 1);
    pushQuad(v, -hx,-hy,-hz,-hx,-hy,hz, -hx, hy,hz, -hx, hy,-hz,-1,0, 0);
    pushQuad(v,  hx,-hy,-hz, hx, hy,-hz, hx, hy,hz,  hx,-hy,hz,  1,0, 0);
    return v;
}

std::vector<Vertex> buildOstoslup(float h, float d) {
    float R=d/sqrtf(3.f), y0=-h/2, y1=h/2;
    float bx[3], bz[3];
    for (int i=0; i<3; i++) {
        float ang=PI/2+i*2*PI/3;
        bx[i]=R*cosf(ang); bz[i]=R*sinf(ang);
    }
    std::vector<Vertex> v;
    for (int i=0; i<3; i++) {
        int j=(i+1)%3;
        v.push_back({0,    y0, 0,    0,-1,0});
        v.push_back({bx[i],y0,bz[i], 0,-1,0});
        v.push_back({bx[j],y0,bz[j], 0,-1,0});
    }
    for (int i=0; i<3; i++) {
        int j=(i+1)%3;
        float ax=bx[j]-bx[i], az=bz[j]-bz[i];
        float ex=0-bx[i], ey=y1-y0, ez=0-bz[i];
        float nx=0*ez-az*ey, ny=az*ex-ax*ez, nz=ax*ey-0*ex;
        float len=sqrtf(nx*nx+ny*ny+nz*nz);
        nx/=len; ny/=len; nz/=len;
        v.push_back({bx[i],y0,bz[i], nx,ny,nz});
        v.push_back({bx[j],y0,bz[j], nx,ny,nz});
        v.push_back({0,    y1,0,      nx,ny,nz});
    }
    return v;
}

std::vector<Vertex> buildCylinder(float h, float r) {
    float y0=-h/2, y1=h/2, step=2*PI/SLICES;
    std::vector<Vertex> v;
    for (int i=0; i<SLICES; i++) {
        float a0=i*step, a1=(i+1)*step;
        float cx0=cosf(a0),cz0=sinf(a0),cx1=cosf(a1),cz1=sinf(a1);
        v.push_back({r*cx0,y0,r*cz0, cx0,0,cz0});
        v.push_back({r*cx1,y0,r*cz1, cx1,0,cz1});
        v.push_back({r*cx1,y1,r*cz1, cx1,0,cz1});
        v.push_back({r*cx0,y0,r*cz0, cx0,0,cz0});
        v.push_back({r*cx1,y1,r*cz1, cx1,0,cz1});
        v.push_back({r*cx0,y1,r*cz0, cx0,0,cz0});
        v.push_back({0,y0,0, 0,-1,0});
        v.push_back({r*cx1,y0,r*cz1, 0,-1,0});
        v.push_back({r*cx0,y0,r*cz0, 0,-1,0});
        v.push_back({0,y1,0, 0,1,0});
        v.push_back({r*cx0,y1,r*cz0, 0,1,0});
        v.push_back({r*cx1,y1,r*cz1, 0,1,0});
    }
    return v;
}

std::vector<Vertex> buildStozek(float h, float r) {
    float y0=-h/2, y1=h/2, step=2*PI/SLICES;
    float sl=sqrtf(r*r+h*h);
    std::vector<Vertex> v;
    for (int i=0; i<SLICES; i++) {
        float a0=i*step, a1=(i+1)*step;
        float cx0=cosf(a0),cz0=sinf(a0),cx1=cosf(a1),cz1=sinf(a1);
        v.push_back({0,y1,0,          h*cx0/sl,r/sl,h*cz0/sl});
        v.push_back({r*cx0,y0,r*cz0, h*cx0/sl,r/sl,h*cz0/sl});
        v.push_back({r*cx1,y0,r*cz1, h*cx1/sl,r/sl,h*cz1/sl});
        v.push_back({0,y0,0, 0,-1,0});
        v.push_back({r*cx1,y0,r*cz1, 0,-1,0});
        v.push_back({r*cx0,y0,r*cz0, 0,-1,0});
    }
    return v;
}

void uploadMesh(int idx, std::vector<Vertex>& verts) {
    glBindVertexArray(vao[idx]);
    glBindBuffer(GL_ARRAY_BUFFER, vbo[idx]);
    glBufferData(GL_ARRAY_BUFFER, verts.size()*sizeof(Vertex), verts.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
}

std::vector<Vertex> currentMesh;

void rebuildMesh() {
    switch (currentShape) {
        case PROSTOPADLOSCIAN: currentMesh=buildProstopadloscian(a,b,c);       break;
        case OSTOSLUP:         currentMesh=buildOstoslup(ost_h,ost_d);         break;
        case CYLINDER:         currentMesh=buildCylinder(cyl_h,cyl_r);         break;
        case STOZEK:           currentMesh=buildStozek(stozek_h,stozek_r);     break;
    }
    uploadMesh(0, currentMesh);
}

GLuint compileShader(GLenum type, const char* src) {
    GLuint s=glCreateShader(type);
    glShaderSource(s,1,&src,nullptr);
    glCompileShader(s);
    return s;
}

GLuint buildProg(const char* vs, const char* fs) {
    GLuint v=compileShader(GL_VERTEX_SHADER,vs);
    GLuint f=compileShader(GL_FRAGMENT_SHADER,fs);
    GLuint p=glCreateProgram();
    glAttachShader(p,v); glAttachShader(p,f);
    glLinkProgram(p);
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

void multMat(float* out, const float* A, const float* B) {
    float tmp[16]={};
    for (int c=0;c<4;c++) for (int r=0;r<4;r++) for (int k=0;k<4;k++)
        tmp[c*4+r]+=A[k*4+r]*B[c*4+k];
    for (int i=0;i<16;i++) out[i]=tmp[i];
}

void identity(float* M) { for(int i=0;i<16;i++) M[i]=(i%5==0)?1:0; }

void perspective(float* M, float fovy, float aspect, float zn, float zf) {
    identity(M);
    float f=1.f/tanf(fovy/2);
    M[0]=f/aspect; M[5]=f;
    M[10]=(zf+zn)/(zn-zf); M[14]=(2*zf*zn)/(zn-zf);
    M[11]=-1; M[15]=0;
}

void translate(float* M, float x, float y, float z) {
    identity(M); M[12]=x; M[13]=y; M[14]=z;
}

void rotateX(float* M, float a) {
    identity(M); float c=cosf(a),s=sinf(a);
    M[5]=c; M[9]=-s; M[6]=s; M[10]=c;
}

void rotateY(float* M, float a) {
    identity(M); float c=cosf(a),s=sinf(a);
    M[0]=c; M[8]=s; M[2]=-s; M[10]=c;
}

void drawText2D(float x, float y, const char* s, float r, float g, float b) {
    glColor3f(r, g, b);
    glRasterPos2f(x, y);
    for (int i=0; s[i]; i++) glutBitmapCharacter(GLUT_BITMAP_8_BY_13, s[i]);
}

void display() {
    int W=glutGet(GLUT_WINDOW_WIDTH), H=glutGet(GLUT_WINDOW_HEIGHT);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

    float proj[16], trans[16], rx[16], ry[16], tmp[16], mvp[16];
    perspective(proj, 45*PI/180, (float)W/H, 0.01f, 100.f);
    translate(trans, 0, 0, -2.5f);
    rotateX(rx, rotX*PI/180);
    rotateY(ry, rotY*PI/180);
    multMat(tmp, rx, ry);
    multMat(mvp, trans, tmp);
    multMat(tmp, proj, mvp);

    float norm[9] = {
        mvp[0],mvp[1],mvp[2],
        mvp[4],mvp[5],mvp[6],
        mvp[8],mvp[9],mvp[10]
    };

    glUseProgram(prog);
    glUniformMatrix4fv(locMVP, 1, GL_FALSE, tmp);
    glUniformMatrix3fv(locNormalMatrix, 1, GL_FALSE, norm);
    glUniform3f(locColor, 0.4f, 0.6f, 1.f);

    glBindVertexArray(vao[0]);
    glDrawArrays(GL_TRIANGLES, 0, currentMesh.size());
    glBindVertexArray(0);

    glUseProgram(0);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluOrtho2D(0,W,0,H);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

    char buf[64];
    int y=H-20;

    const char* shapeName="";
    switch(currentShape){
        case PROSTOPADLOSCIAN: shapeName="1: Prostopadloscian"; break;
        case OSTOSLUP:         shapeName="2: Ostoslup";         break;
        case CYLINDER:         shapeName="3: Cylinder";         break;
        case STOZEK:           shapeName="4: Stozek";           break;
    }
    drawText2D(10,y,shapeName, 1,1,0.3f); y-=20;

    struct { const char* name; float val; } params[3];
    int np=0;
    switch(currentShape){
        case PROSTOPADLOSCIAN: params[0]={"a",a};params[1]={"b",b};params[2]={"c",c};np=3; break;
        case OSTOSLUP:         params[0]={"h",ost_h};params[1]={"d",ost_d};np=2;           break;
        case CYLINDER:         params[0]={"h",cyl_h};params[1]={"r",cyl_r};np=2;           break;
        case STOZEK:           params[0]={"h",stozek_h};params[1]={"r",stozek_r};np=2;     break;
    }
    for (int i=0; i<np; i++) {
        snprintf(buf,sizeof(buf),"%s%s = %.2f", i==selectedParam?"-> ":"   ", params[i].name, params[i].val);
        float fg=i==selectedParam?1.f:0.8f, fr=i==selectedParam?0.3f:0.8f;
        drawText2D(10,y,buf, fr,fg,fr); y-=17;
    }
    y-=8;
    drawText2D(10,y,"1-4: bryla  lp/rp: param  gora/dol: wartosc", 0.5f,0.5f,0.5f);

    glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);

    glutSwapBuffers();
}

void reshape(int w, int h) { glViewport(0,0,w,h); }

void keyboard(unsigned char key, int, int) {
    switch(key) {
        case '1': currentShape=PROSTOPADLOSCIAN; selectedParam=0; rebuildMesh(); break;
        case '2': currentShape=OSTOSLUP;         selectedParam=0; rebuildMesh(); break;
        case '3': currentShape=CYLINDER;         selectedParam=0; rebuildMesh(); break;
        case '4': currentShape=STOZEK;           selectedParam=0; rebuildMesh(); break;
        case 27: exit(0);
    }
    glutPostRedisplay();
}

void special(int key, int, int) {
    int maxP=(currentShape==PROSTOPADLOSCIAN)?3:2;
    if (key==GLUT_KEY_LEFT)  selectedParam=(selectedParam+maxP-1)%maxP;
    if (key==GLUT_KEY_RIGHT) selectedParam=(selectedParam+1)%maxP;
    float dir=(key==GLUT_KEY_UP)?1.f:-1.f;
    if (key==GLUT_KEY_UP||key==GLUT_KEY_DOWN) {
        switch(currentShape){
            case PROSTOPADLOSCIAN:
                if(selectedParam==0) a      =fmaxf(0.05f,a+dir*0.05f);
                if(selectedParam==1) b      =fmaxf(0.05f,b+dir*0.05f);
                if(selectedParam==2) c      =fmaxf(0.05f,c+dir*0.05f);
                break;
            case OSTOSLUP:
                if(selectedParam==0) ost_h  =fmaxf(0.05f,ost_h+dir*0.05f);
                if(selectedParam==1) ost_d  =fmaxf(0.05f,ost_d+dir*0.05f);
                break;
            case CYLINDER:
                if(selectedParam==0) cyl_h  =fmaxf(0.05f,cyl_h+dir*0.05f);
                if(selectedParam==1) cyl_r  =fmaxf(0.05f,cyl_r+dir*0.05f);
                break;
            case STOZEK:
                if(selectedParam==0) stozek_h=fmaxf(0.05f,stozek_h+dir*0.05f);
                if(selectedParam==1) stozek_r=fmaxf(0.05f,stozek_r+dir*0.05f);
                break;
        }
        rebuildMesh();
    }
    glutPostRedisplay();
}

void mouse(int btn, int state, int x, int y) {
    if (btn==GLUT_LEFT_BUTTON) { dragging=(state==GLUT_DOWN); lastMX=x; lastMY=y; }
}

void motion(int x, int y) {
    if (!dragging) return;
    rotY+=(x-lastMX)*0.5f; rotX+=(y-lastMY)*0.5f;
    lastMX=x; lastMY=y;
    glutPostRedisplay();
}

int main(int argc, char** argv) {
    glutInit(&argc,argv);
    glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGB|GLUT_DEPTH);
    glutInitWindowSize(700,600);
    glutCreateWindow("");

    glewExperimental=GL_TRUE;
    glewInit();

    prog = buildProg(vertSrc, fragSrc);

    locMVP          = glGetUniformLocation(prog, "uMVP");
    locColor        = glGetUniformLocation(prog, "uColor");
    locNormalMatrix = glGetUniformLocation(prog, "uNorm");

    glGenVertexArrays(2,vao);
    glGenBuffers(2,vbo);
    rebuildMesh();

    glClearColor(0.08f,0.08f,0.12f,1.f);
    glEnable(GL_DEPTH_TEST);
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(special);
    glutMouseFunc(mouse);
    glutMotionFunc(motion);
    glutMainLoop();
}
