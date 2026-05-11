#include <GL/glew.h>
#include <GL/glut.h>
#include <cmath>
#include <vector>

int   N = 6;
float d = 0.3f;

GLuint prog, vaoFill, vboFill, vaoLine, vboLine;
GLint  locColor, locProj;

const char* vertSrc = R"(
#version 330 core
layout(location = 0) in vec2 aPos;
uniform mat4 uProj;
void main() { gl_Position = uProj * vec4(aPos, 0.0, 1.0); }
)";

const char* fragSrc = R"(
#version 330 core
uniform vec3 uColor;
out vec4 FragColor;
void main() { FragColor = vec4(uColor, 1.0); }
)";

void buildGeometry() {
    float R    = d / (2.f * sinf(M_PI / N));
    float step = 2.f * M_PI / N;
    float off  = M_PI / 2.f;

    std::vector<float> fill = {0.f, 0.f};
    for (int i = 0; i <= N; i++) {
        fill.push_back(R * cosf(off + i * step));
        fill.push_back(R * sinf(off + i * step));
    }

    std::vector<float> line;
    for (int i = 0; i < N; i++) {
        line.push_back(R * cosf(off + i * step));
        line.push_back(R * sinf(off + i * step));
    }

    glBindVertexArray(vaoFill);
    glBindBuffer(GL_ARRAY_BUFFER, vboFill);
    glBufferData(GL_ARRAY_BUFFER, fill.size() * sizeof(float), fill.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);

    glBindVertexArray(vaoLine);
    glBindBuffer(GL_ARRAY_BUFFER, vboLine);
    glBufferData(GL_ARRAY_BUFFER, line.size() * sizeof(float), line.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);
}

void display() {
    glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(prog);

    float p[16] = {};
    p[0]=1; p[5]=1; p[10]=-1; p[15]=1;
    glUniformMatrix4fv(locProj, 1, GL_FALSE, p);

    glUniform3f(locColor, 0.2f, 0.6f, 1.0f);
    glBindVertexArray(vaoFill);
    glDrawArrays(GL_TRIANGLE_FAN, 0, N + 2);

    glUniform3f(locColor, 1.f, 1.f, 1.f);
    glLineWidth(2.f);
    glBindVertexArray(vaoLine);
    glDrawArrays(GL_LINE_LOOP, 0, N);

    glBindVertexArray(0);
    glutSwapBuffers();
}

void keyboard(unsigned char key, int, int) {
    if (key == '+' && N < 100) { N++; buildGeometry(); }
    if (key == '-' && N >   3) { N--; buildGeometry(); }
    if (key == 27) exit(0);
    glutPostRedisplay();
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(600, 600);
    glutCreateWindow("");

    glewExperimental = GL_TRUE;
    glewInit();

    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertSrc, nullptr);
    glCompileShader(vs);

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragSrc, nullptr);
    glCompileShader(fs);

    prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);

    locColor = glGetUniformLocation(prog, "uColor");
    locProj  = glGetUniformLocation(prog, "uProj");

    glGenVertexArrays(1, &vaoFill); glGenBuffers(1, &vboFill);
    glGenVertexArrays(1, &vaoLine); glGenBuffers(1, &vboLine);
    buildGeometry();

    glClearColor(0.08f, 0.08f, 0.12f, 1.f);
    glutDisplayFunc(display);
    glutReshapeFunc([](int w, int h){ glViewport(0,0,w,h); });
    glutKeyboardFunc(keyboard);
    glutMainLoop();
}
