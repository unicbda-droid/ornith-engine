#pragma once
#include <GL/glew.h>

struct Texture {
    GLuint id = 0;
    int width = 0, height = 0, channels = 0;
    bool load(const char* path, bool srgb = false);
    bool load_from_memory(const unsigned char* data, int len, bool srgb = false);
    void bind(int unit = 0) const;
    static Texture make_white();
    ~Texture();
};
