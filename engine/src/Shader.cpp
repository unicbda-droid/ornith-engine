#include "engine/Shader.h"
#include <cstdio>
#include <vector>

static GLuint compile_shader(const char* src, GLenum type) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        fprintf(stderr, "shader compile error (%s): %s\n",
            type == GL_VERTEX_SHADER ? "vert" : "frag", log);
        return 0;
    }
    return s;
}

bool Shader::compile(const char* vert_src, const char* frag_src) {
    GLuint vs = compile_shader(vert_src, GL_VERTEX_SHADER);
    GLuint fs = compile_shader(frag_src, GL_FRAGMENT_SHADER);
    if (!vs || !fs) return false;
    program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        fprintf(stderr, "shader link error: %s\n", log);
        return false;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return true;
}

void Shader::uniform(const char* name, int v) const {
    glUniform1i(glGetUniformLocation(program, name), v);
}
void Shader::uniform(const char* name, float v) const {
    glUniform1f(glGetUniformLocation(program, name), v);
}
void Shader::uniform(const char* name, float a, float b) const {
    glUniform2f(glGetUniformLocation(program, name), a, b);
}
void Shader::uniform(const char* name, float a, float b, float c) const {
    glUniform3f(glGetUniformLocation(program, name), a, b, c);
}
void Shader::uniform(const char* name, float a, float b, float c, float d) const {
    glUniform4f(glGetUniformLocation(program, name), a, b, c, d);
}
void Shader::uniform_matrix(const char* name, const float* m) const {
    glUniformMatrix4fv(glGetUniformLocation(program, name), 1, GL_FALSE, m);
}
