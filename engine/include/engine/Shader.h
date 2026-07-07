#pragma once
#include <GL/glew.h>
#include <string>

struct Shader {
    GLuint program = 0;
    bool compile(const char* vert_src, const char* frag_src);
    void use() const { glUseProgram(program); }
    void uniform(const char* name, int v) const;
    void uniform(const char* name, float v) const;
    void uniform(const char* name, float a, float b) const;
    void uniform(const char* name, float a, float b, float c) const;
    void uniform(const char* name, float a, float b, float c, float d) const;
    void uniform_matrix(const char* name, const float* m) const;
    ~Shader() { if (program) glDeleteProgram(program); }
};
