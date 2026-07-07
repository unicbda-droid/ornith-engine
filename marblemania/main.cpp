#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <string>
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#pragma comment(lib, "opengl32.lib")

// ======================== MATH ========================
struct vec3 {
    float x, y, z;
    vec3(float x=0, float y=0, float z=0): x(x), y(y), z(z) {}
    vec3 operator+(vec3 v) const { return {x+v.x, y+v.y, z+v.z}; }
    vec3 operator-(vec3 v) const { return {x-v.x, y-v.y, z-v.z}; }
    vec3 operator*(float s) const { return {x*s, y*s, z*s}; }
    vec3 operator/(float s) const { float i=1.0f/s; return {x*i, y*i, z*i}; }
    vec3 operator-() const { return {-x, -y, -z}; }
    vec3& operator+=(vec3 v) { x+=v.x; y+=v.y; z+=v.z; return *this; }
    float dot(vec3 v) const { return x*v.x + y*v.y + z*v.z; }
    vec3 cross(vec3 v) const { return {y*v.z - z*v.y, z*v.x - x*v.z, x*v.y - y*v.x}; }
    float len() const { return sqrtf(x*x + y*y + z*z); }
    vec3 norm() const { float l = len(); return l > 0.0001f ? *this * (1.0f/l) : vec3(0,0,0); }
};

struct mat4 {
    float m[16] = {};
    mat4() {}
    static mat4 id() { mat4 r; r.m[0]=r.m[5]=r.m[10]=r.m[15]=1; return r; }
    static mat4 persp(float fov, float ar, float n, float f) {
        mat4 r; float t = 1.0f/tanf(fov/2);
        r.m[0]=t/ar; r.m[5]=t; r.m[10]=(f+n)/(n-f); r.m[11]=-1; r.m[14]=2*f*n/(n-f);
        return r;
    }
    static mat4 ortho(float l, float r, float b, float t, float n, float f) {
        mat4 o;
        o.m[0]=2/(r-l); o.m[5]=2/(t-b); o.m[10]=-2/(f-n);
        o.m[12]=-(r+l)/(r-l); o.m[13]=-(t+b)/(t-b); o.m[14]=-(f+n)/(f-n);
        o.m[15]=1;
        return o;
    }
    static mat4 lookat(vec3 e, vec3 c, vec3 u) {
        vec3 f = (c-e).norm(), s = f.cross(u).norm(), t2 = s.cross(f);
        mat4 r = id();
        r.m[0]=s.x; r.m[4]=s.y; r.m[8]=s.z;
        r.m[1]=t2.x; r.m[5]=t2.y; r.m[9]=t2.z;
        r.m[2]=-f.x; r.m[6]=-f.y; r.m[10]=-f.z;
        r.m[12]=-s.dot(e); r.m[13]=-t2.dot(e); r.m[14]=f.dot(e);
        return r;
    }
    static mat4 trans(vec3 v) { mat4 r = id(); r.m[12]=v.x; r.m[13]=v.y; r.m[14]=v.z; return r; }
    static mat4 scale(vec3 v) { mat4 r = id(); r.m[0]=v.x; r.m[5]=v.y; r.m[10]=v.z; return r; }
    static mat4 rot(float a, vec3 ax) {
        float c = cosf(a), s = sinf(a), t = 1-c;
        float x = ax.x, y = ax.y, z = ax.z;
        mat4 r;
        r.m[0]=t*x*x+c;   r.m[4]=t*x*y-s*z; r.m[8]=t*x*z+s*y;
        r.m[1]=t*x*y+s*z; r.m[5]=t*y*y+c;   r.m[9]=t*y*z-s*x;
        r.m[2]=t*x*z-s*y; r.m[6]=t*y*z+s*x; r.m[10]=t*z*z+c;
        r.m[15]=1;
        return r;
    }
    mat4 operator*(mat4 r) const {
        mat4 res;
        for (int i=0; i<4; i++) for (int j=0; j<4; j++)
            res.m[i*4+j] = m[j]*r.m[i*4] + m[4+j]*r.m[i*4+1] + m[8+j]*r.m[i*4+2] + m[12+j]*r.m[i*4+3];
        return res;
    }
};

// ======================== GLOBALS ========================
GLFWwindow* window = nullptr;
int fbW = 1024, fbH = 768;
GLuint shader = 0, ball_shader = 0, shadow_shader = 0, ball_tex = 0, ball_norm = 0;

// Camera
vec3 ball_pos(0, 0.5f, 0);
float cam_theta = 0, cam_phi = 0.6f, cam_dist = 8;
vec3 cam_eye(8, 6, 8), cam_center(0,0,0);
mat4 cam_view, cam_proj;

// Physics
vec3 velocity(0,0,0);
float accel_force = 10.0f;
float damping = 0.985f;
float max_speed = 20.0f;
float ball_r = 0.5f;
float world_half = 30.0f;

// Ball rotation
float ball_angle = 0;
vec3 ball_axis(0,0,1);

// Input
bool w_pressed = false, s_pressed = false, a_pressed = false, d_pressed = false;

// Meshes
struct Mesh { GLuint vao=0, vbo=0; int count=0; };
Mesh ground_mesh, ball_mesh, shadow_mesh, finish_mesh, sky_mesh;
bool meshes_ready = false;

// Font
#define FONT_ATLAS_W 512
#define FONT_ATLAS_H 512
static unsigned char* ttf_data = nullptr;
static int ttf_len = 0;
GLuint font_tex = 0, text_shader = 0, text_vao = 0, text_vbo = 0;
stbtt_bakedchar font_cdata[96];
unsigned char font_atlas[FONT_ATLAS_W * FONT_ATLAS_H] = {0};
int font_px = 0;
bool font_ready = false;
bool need_font_rebake = true;

// Level system
struct Level { vec3 start; vec3 finish; };
Level levels[] = {
    {{0, 0.5f, 0}, {12, 0, 10}},
    {{-8, 0.5f, -6}, {15, 0, -2}},
    {{4, 0.5f, -10}, {-10, 0, 8}},
    {{-6, 0.5f, 12}, {8, 0, -14}},
    {{0, 0.5f, 0}, {0, 0, 0}},
};
int num_levels = 5;
int current_level = 0;
enum GameState { PLAYING, LEVEL_COMPLETE, GAME_COMPLETE };
GameState gstate = PLAYING;
float complete_timer = 0;
const float complete_delay = 2.0f;
float finish_r = 1.5f;
bool level_fresh = true;

// ======================== SHADER HELPERS ========================
void add_vert(std::vector<float>& v, vec3 p, vec3 n, vec3 c) {
    v.insert(v.end(), {p.x,p.y,p.z, n.x,n.y,n.z, c.x,c.y,c.z});
}
vec3 fnormal(vec3 a, vec3 b, vec3 c) { return (b-a).cross(c-a).norm(); }

void build_mesh(Mesh& m, const std::vector<float>& v) {
    if (m.vao) glDeleteVertexArrays(1, &m.vao);
    if (m.vbo) glDeleteBuffers(1, &m.vbo);
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, v.size()*4, v.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,9*4,(void*)0); glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,9*4,(void*)(3*4)); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,9*4,(void*)(6*4)); glEnableVertexAttribArray(2);
    m.count = (int)v.size()/9;
}

bool compile_shader() {
    auto c = [](GLuint t, const char* s) -> GLuint {
        GLuint sh = glCreateShader(t);
        glShaderSource(sh, 1, &s, nullptr);
        glCompileShader(sh);
        GLint ok; glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
        if (!ok) { char l[512]; glGetShaderInfoLog(sh,512,nullptr,l); fprintf(stderr,"Shader error:\n%s\n",l); }
        return ok ? sh : 0;
    };
    const char* vs = "#version 330 core\n"
        "layout(location=0)in vec3 aP;layout(location=1)in vec3 aN;layout(location=2)in vec3 aC;"
        "uniform mat4 uMVP,uM;uniform vec3 uLD;out vec3 vN,vC,vP;"
        "void main(){vec4 wp=uM*vec4(aP,1);vP=wp.xyz;vN=mat3(transpose(inverse(uM)))*aN;vC=aC;gl_Position=uMVP*vec4(aP,1);}";
    const char* fs = "#version 330 core\n"
        "in vec3 vN,vC,vP;uniform vec3 uVP,uLD;uniform float uAmb;uniform vec3 uCol;"
        "out vec4 F;"
        "void main(){vec3 col=vC*uCol;vec3 n=normalize(vN);vec3 ld=normalize(-uLD);float df=max(dot(n,ld),0);"
        "vec3 vd=normalize(uVP-vP);vec3 rd=reflect(ld,n);float sp=pow(max(dot(vd,rd),0),64);"
        "float sh=step(0.001,df);vec3 amb=uAmb*col;vec3 dif=df*col;vec3 spe=sh*sp*vec3(0.9,0.92,0.95);"
        "F=vec4(min(amb+dif+spe,vec3(1)),1);}";
    GLuint vs_h = c(GL_VERTEX_SHADER, vs);
    GLuint fs_h = c(GL_FRAGMENT_SHADER, fs);
    if (!vs_h || !fs_h) return false;
    shader = glCreateProgram();
    glAttachShader(shader, vs_h);
    glAttachShader(shader, fs_h);
    glLinkProgram(shader);
    GLint ok; glGetProgramiv(shader, GL_LINK_STATUS, &ok);
    glDeleteShader(vs_h); glDeleteShader(fs_h);
    return ok ? true : false;
}

// ======================== BALL TEXTURE ========================
void gen_ball_tex() {
    int w = 256, h = 256;
    // Dimple data for normal map generation
    const int nd = 300;
    float golden = 3.141593f * (3 - sqrtf(5));
    vec3 dimples[nd];
    for (int i = 0; i < nd; i++) {
        float y = 1 - 2.0f*i/nd;
        float rad = sqrtf(1 - y*y);
        float th = golden * i;
        dimples[i] = {cosf(th)*rad, y, sinf(th)*rad};
    }
    float dp_ang = 0.16f, dp_depth = 0.04f, cos_dp = cosf(dp_ang);
    float r = ball_r;

    // Generate base color texture
    std::vector<unsigned char> col(w*h*3);
    std::vector<unsigned char> nm(w*h*3);
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            float u = (float)i/w, v = (float)j/h;
            float theta = 3.141593f * v, phi = 6.283185f * u;
            float dx = sinf(theta)*cosf(phi), dy = cosf(theta), dz = sinf(theta)*sinf(phi);
            float displ = 0;
            for (int d = 0; d < nd; d++) {
                float dot = dx*dimples[d].x + dy*dimples[d].y + dz*dimples[d].z;
                if (dot > cos_dp) {
                    float d_ = (dot - cos_dp) / (1 - cos_dp);
                    if (d_ > displ) displ = d_;
                }
            }
            displ *= dp_depth * r;

            // Base color with dimple darkening
            float shade = 1.0f - displ * 0.4f;
            int idx = (j*w+i)*3;
            col[idx]=(unsigned char)(180*shade); col[idx+1]=(unsigned char)(162*shade); col[idx+2]=(unsigned char)(138*shade);

            // Normal via finite differences
            float eps = 0.001f;
            float du = 6.283185f/w, dv = 3.141593f/h;
            float u1 = (float)(i+1)/w, v1 = (float)(j+1)/h;
            if (i+1 >= w) u1 = 0.001f; if (j+1 >= h) v1 = 0.001f;
            float theta1 = 3.141593f*v, phi1 = 6.283185f*u1;
            float theta2 = 3.141593f*v1, phi2 = 6.283185f*u;
            auto pos = [&](float t, float p)->vec3{
                float cx=sinf(t)*cosf(p), cy=cosf(t), cz=sinf(t)*sinf(p);
                float d = 0;
                for (int k=0;k<nd;k++){float dt=cx*dimples[k].x+cy*dimples[k].y+cz*dimples[k].z;if(dt>cos_dp){float dd=(dt-cos_dp)/(1-cos_dp);if(dd>d)d=dd;}}
                d*=dp_depth*r;
                return vec3(cx*(r-d),cy*(r-d),cz*(r-d));
            };
            vec3 p = pos(theta, phi);
            vec3 pu = pos(theta1, phi1);
            vec3 pv = pos(theta2, phi2);
            vec3 n = (pu-p).cross(pv-p).norm();
            nm[idx]=(unsigned char)((n.x*0.5f+0.5f)*255);
            nm[idx+1]=(unsigned char)((n.y*0.5f+0.5f)*255);
            nm[idx+2]=(unsigned char)((n.z*0.5f+0.5f)*255);
        }
    }
    glGenTextures(1,&ball_tex); glBindTexture(GL_TEXTURE_2D,ball_tex);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,col.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);

    glGenTextures(1,&ball_norm); glBindTexture(GL_TEXTURE_2D,ball_norm);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGB,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,nm.data());
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
}

bool compile_ball_shader() {
    auto c=[](GLuint t,const char*s)->GLuint{GLuint sh=glCreateShader(t);glShaderSource(sh,1,&s,nullptr);glCompileShader(sh);GLint ok;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);if(!ok){char l[512];glGetShaderInfoLog(sh,512,nullptr,l);fprintf(stderr,"BS:%s\n",l);return 0;}return sh;};
    const char*vs="#version 330 core\nlayout(location=0)in vec3 aP;layout(location=1)in vec3 aN;layout(location=2)in vec3 aU;uniform mat4 uMVP,uM;out vec3 vN,vP;out vec2 vU;void main(){vec4 wp=uM*vec4(aP,1);vP=wp.xyz;vN=mat3(uM)*aN;vU=aU.xy;gl_Position=uMVP*vec4(aP,1);}";
    const char*fs="#version 330 core\nin vec3 vN,vP;in vec2 vU;uniform vec3 uVP,uLD,uCol;uniform float uAmb;uniform sampler2D uTex,uNMap;uniform mat3 uMN;out vec4 F;void main(){vec3 tx=texture(uTex,vU).rgb;vec3 col=tx*uCol;vec3 nm=texture(uNMap,vU).rgb*2-1;vec3 n=normalize(mix(vN,uMN*nm,0.25));vec3 ld=normalize(-uLD);float df=max(dot(n,ld),0);vec3 vd=normalize(uVP-vP);vec3 rd=reflect(ld,n);float sp=pow(max(dot(vd,rd),0),32);float rim=pow(1-max(dot(n,vd),0),3)*0.3;F=vec4(col*(uAmb+df+rim)+sp*0.1,1);}";
    GLuint vs_h=c(GL_VERTEX_SHADER,vs),fs_h=c(GL_FRAGMENT_SHADER,fs);
    if(!vs_h||!fs_h)return false;
    ball_shader=glCreateProgram();glAttachShader(ball_shader,vs_h);glAttachShader(ball_shader,fs_h);glLinkProgram(ball_shader);
    GLint ok;glGetProgramiv(ball_shader,GL_LINK_STATUS,&ok);glDeleteShader(vs_h);glDeleteShader(fs_h);
    return ok?true:false;
}

void init_shadow() {
    auto c=[](GLuint t,const char*s)->GLuint{GLuint sh=glCreateShader(t);glShaderSource(sh,1,&s,nullptr);glCompileShader(sh);GLint ok;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);if(!ok){char l[512];glGetShaderInfoLog(sh,512,nullptr,l);fprintf(stderr,"SS:%s\n",l);return 0;}return sh;};
    const char*vs="#version 330 core\nlayout(location=0)in vec3 aP;uniform mat4 uMVP;void main(){gl_Position=uMVP*vec4(aP,1);}";
    const char*fs="#version 330 core\nuniform vec4 uColor;out vec4 F;void main(){F=uColor;}";
    GLuint v=c(GL_VERTEX_SHADER,vs),f=c(GL_FRAGMENT_SHADER,fs);
    if(!v||!f)return;
    shadow_shader=glCreateProgram();glAttachShader(shadow_shader,v);glAttachShader(shadow_shader,f);glLinkProgram(shadow_shader);
    GLint ok;glGetProgramiv(shadow_shader,GL_LINK_STATUS,&ok);glDeleteShader(v);glDeleteShader(f);
    if(!ok)fprintf(stderr,"shadow shader link failed\n");
}

// ======================== MESH GENERATION ========================
void gen_ground() {
    std::vector<float> v;
    int divs = 60;
    float half = world_half;
    float step = 2.0f * half / divs;
    for (int x = 0; x < divs; x++) {
        for (int z = 0; z < divs; z++) {
            float x0 = -half + x*step, x1 = -half + (x+1)*step;
            float z0 = -half + z*step, z1 = -half + (z+1)*step;
            bool light = (x + z) % 2 == 0;
            vec3 col = light ? vec3(0.32f,0.35f,0.42f) : vec3(0.20f,0.22f,0.28f);
            vec3 n(0,1,0);
            add_vert(v,{x0,0,z0},n,col); add_vert(v,{x1,0,z0},n,col); add_vert(v,{x1,0,z1},n,col);
            add_vert(v,{x0,0,z0},n,col); add_vert(v,{x1,0,z1},n,col); add_vert(v,{x0,0,z1},n,col);
        }
    }
    build_mesh(ground_mesh, v);
}

void gen_ball() {
    std::vector<float> v;
    int sl = 64, st = 48;
    float r = ball_r;

    // Dimple centers (Fibonacci sphere)
    const int nd = 300;
    vec3 dimples[nd];
    float golden = 3.141593f * (3 - sqrtf(5));
    for (int i = 0; i < nd; i++) {
        float y = 1 - 2.0f*i/nd;
        float rad = sqrtf(1 - y*y);
        float th = golden * i;
        dimples[i] = {cosf(th)*rad, y, sinf(th)*rad};
    }

    float dp_ang = 0.16f, dp_depth = 0.04f, cos_dp = cosf(dp_ang);
    int verts = (st+1)*(sl+1);
    std::vector<float> px(verts), py(verts), pz(verts);
    std::vector<float> anx(verts,0), any(verts,0), anz(verts,0);
    std::vector<int> anc(verts,0);

    // Pass 1: compute vertex positions
    for (int j = 0; j <= st; j++) {
        float t = (float)j/st * 3.141593f;
        float ct = cosf(t), stt = sinf(t);
        for (int i = 0; i <= sl; i++) {
            float a = 6.283185f*i/sl;
            float ndx = stt*cosf(a), ndy = -ct, ndz = stt*sinf(a);
            float displ = 0;
            for (int d = 0; d < nd; d++) {
                float dot = ndx*dimples[d].x + ndy*dimples[d].y + ndz*dimples[d].z;
                if (dot > cos_dp) {
                    float d_ = (dot - cos_dp) / (1 - cos_dp);
                    if (d_ > displ) displ = d_;
                }
            }
            displ *= dp_depth * r;
            int idx = j*(sl+1)+i;
            px[idx] = ndx*(r-displ); py[idx] = ndy*(r-displ); pz[idx] = ndz*(r-displ);
        }
    }

    // Pass 2: accumulate face normals (area-weighted)
    for (int j = 0; j < st; j++) {
        for (int i = 0; i < sl; i++) {
            int i00=j*(sl+1)+i, i01=j*(sl+1)+i+1, i10=(j+1)*(sl+1)+i, i11=(j+1)*(sl+1)+i+1;
            vec3 p00(px[i00],py[i00],pz[i00]), p01(px[i01],py[i01],pz[i01]);
            vec3 p10(px[i10],py[i10],pz[i10]), p11(px[i11],py[i11],pz[i11]);
            vec3 n0 = (p01-p00).cross(p11-p00);
            vec3 n1 = (p11-p00).cross(p10-p00);
            anx[i00]+=n0.x; any[i00]+=n0.y; anz[i00]+=n0.z; anc[i00]++;
            anx[i01]+=n0.x; any[i01]+=n0.y; anz[i01]+=n0.z; anc[i01]++;
            anx[i11]+=n0.x; any[i11]+=n0.y; anz[i11]+=n0.z; anc[i11]++;
            anx[i00]+=n1.x; any[i00]+=n1.y; anz[i00]+=n1.z; anc[i00]++;
            anx[i11]+=n1.x; any[i11]+=n1.y; anz[i11]+=n1.z; anc[i11]++;
            anx[i10]+=n1.x; any[i10]+=n1.y; anz[i10]+=n1.z; anc[i10]++;
        }
    }

    // Pass 3: normalize averaged normals
    for (int i = 0; i < verts; i++) {
        if (anc[i] > 0) {
            float s = 1.0f / anc[i];
            vec3 n(anx[i]*s, any[i]*s, anz[i]*s);
            float l = n.len();
            if (l > 0.0001f) { float il = 1.0f/l; anx[i]=n.x*il; any[i]=n.y*il; anz[i]=n.z*il; }
            else { anx[i]=0; any[i]=1; anz[i]=0; }
        } else { anx[i]=0; any[i]=1; anz[i]=0; }
    }

    // Pass 4: build mesh with averaged normals
    for (int j = 0; j < st; j++) {
        for (int i = 0; i < sl; i++) {
            int i00=j*(sl+1)+i, i01=j*(sl+1)+i+1, i10=(j+1)*(sl+1)+i, i11=(j+1)*(sl+1)+i+1;
            vec3 p00(px[i00],py[i00],pz[i00]), p01(px[i01],py[i01],pz[i01]);
            vec3 p10(px[i10],py[i10],pz[i10]), p11(px[i11],py[i11],pz[i11]);
            vec3 n00(anx[i00],any[i00],anz[i00]), n01(anx[i01],any[i01],anz[i01]);
            vec3 n10(anx[i10],any[i10],anz[i10]), n11(anx[i11],any[i11],anz[i11]);
            float u0=(float)i/sl, u1=(float)(i+1)/sl, vt0=(float)j/st, vt1=(float)(j+1)/st;
            add_vert(v,p00,n00,vec3(u0,vt0,0)); add_vert(v,p01,n01,vec3(u1,vt0,0));
            add_vert(v,p11,n11,vec3(u1,vt1,0)); add_vert(v,p00,n00,vec3(u0,vt0,0));
            add_vert(v,p11,n11,vec3(u1,vt1,0)); add_vert(v,p10,n10,vec3(u0,vt1,0));
        }
    }
    build_mesh(ball_mesh, v);
}

void gen_shadow() {
    std::vector<float> v;
    vec3 n(0,1,0), col(0.12f,0.14f,0.18f);
    int sl = 20;
    for (int i = 0; i < sl; i++) {
        float a0 = 6.283185f*i/sl, a1 = 6.283185f*(i+1)/sl;
        vec3 p0(cosf(a0),0,sinf(a0)), p1(cosf(a1),0,sinf(a1));
        add_vert(v,{0,0,0},n,col); add_vert(v,p0,n,col); add_vert(v,p1,n,col);
    }
    build_mesh(shadow_mesh, v);
}

void gen_finish() {
    std::vector<float> v;
    vec3 n(0,1,0), col(1,0.85f,0.25f);
    int sl = 24;
    float r = finish_r;
    for (int i = 0; i < sl; i++) {
        float a0 = 6.283185f*i/sl, a1 = 6.283185f*(i+1)/sl;
        vec3 p0(r*cosf(a0),0,r*sinf(a0)), p1(r*cosf(a1),0,r*sinf(a1));
        add_vert(v,{0,0,0},n,col); add_vert(v,p0,n,col); add_vert(v,p1,n,col);
    }
    build_mesh(finish_mesh, v);
}

void gen_sky() {
    std::vector<float> v;
    int sl = 24, st = 8;
    float r = 80;
    for (int j = 0; j < st; j++) {
        float t0 = (float)j/st * 3.14159f/2;
        float t1 = (float)(j+1)/st * 3.14159f/2;
        float r0 = r*sinf(t0), r1 = r*sinf(t1);
        float y0 = r*cosf(t0), y1 = r*cosf(t1);
        float f0 = (float)j/st, f1 = (float)(j+1)/st;
        auto lerp = [&](vec3 a, vec3 b, float t){ return vec3(a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t); };
        vec3 top(0.05f,0.08f,0.20f), bot(0.18f,0.22f,0.38f);
        vec3 c0 = lerp(top,bot,f0), c1 = lerp(top,bot,f1);
        for (int i = 0; i < sl; i++) {
            float a0 = 6.283185f*i/sl, a1 = 6.283185f*(i+1)/sl;
            vec3 p00(r0*cosf(a0),y0,r0*sinf(a0)), p01(r0*cosf(a1),y0,r0*sinf(a1));
            vec3 p10(r1*cosf(a0),y1,r1*sinf(a0)), p11(r1*cosf(a1),y1,r1*sinf(a1));
            add_vert(v,p00,vec3(0,0,0),c0); add_vert(v,p01,vec3(0,0,0),c0);
            add_vert(v,p11,vec3(0,0,0),c1);
            add_vert(v,p00,vec3(0,0,0),c0); add_vert(v,p11,vec3(0,0,0),c1);
            add_vert(v,p10,vec3(0,0,0),c1);
        }
    }
    build_mesh(sky_mesh, v);
}

void gen_meshes() {
    meshes_ready = false;
    gen_ground();
    gen_ball();
    gen_shadow();
    gen_finish();
    gen_sky();
    meshes_ready = true;
}

// ======================== FONT / TEXT ========================
void bake_font(int px) {
    if (!ttf_data) return;
    font_px = px;
    memset(font_atlas, 0, FONT_ATLAS_W * FONT_ATLAS_H);
    stbtt_BakeFontBitmap(ttf_data, 0, (float)px, font_atlas, FONT_ATLAS_W, FONT_ATLAS_H, 32, 96, font_cdata);
    glBindTexture(GL_TEXTURE_2D, font_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, FONT_ATLAS_W, FONT_ATLAS_H, 0, GL_RED, GL_UNSIGNED_BYTE, font_atlas);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    need_font_rebake = false;
}

bool init_font() {
    const char* fps[] = {"C:\\Windows\\Fonts\\consola.ttf","C:\\Windows\\Fonts\\lucon.ttf",
        "C:\\Windows\\Fonts\\cour.ttf","C:\\Windows\\Fonts\\arial.ttf","C:\\Windows\\Fonts\\segoeui.ttf"};
    for (const char* fp : fps) {
        FILE* f = fopen(fp,"rb"); if (!f) continue;
        fseek(f,0,SEEK_END); ttf_len = ftell(f); fseek(f,0,SEEK_SET);
        ttf_data = (unsigned char*)malloc(ttf_len);
        if (ttf_data) fread(ttf_data, 1, ttf_len, f);
        fclose(f);
        if (ttf_data) break;
    }
    if (!ttf_data) return false;
    glGenTextures(1, &font_tex);
    const char* vs = "#version 330 core\nlayout(location=0)in vec2 aP;layout(location=1)in vec2 aU;layout(location=2)in vec4 aC;uniform mat4 uP;out vec2 vU;out vec4 vC;void main(){gl_Position=uP*vec4(aP,0,1);vU=aU;vC=aC;}";
    const char* fs = "#version 330 core\nin vec2 vU;in vec4 vC;uniform sampler2D uT;out vec4 F;void main(){float a=texture(uT,vU).r;F=vec4(vC.rgb*a,vC.a*a);}";
    auto comp = [](GLuint t, const char* s)->GLuint{GLuint sh=glCreateShader(t);glShaderSource(sh,1,&s,nullptr);glCompileShader(sh);GLint ok;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);if(!ok){char l[512];glGetShaderInfoLog(sh,512,nullptr,l);fprintf(stderr,"TS:%s\n",l);return 0;}return sh;};
    GLuint v=comp(GL_VERTEX_SHADER,vs), f=comp(GL_FRAGMENT_SHADER,fs);
    if (!v||!f) return false;
    text_shader=glCreateProgram(); glAttachShader(text_shader,v); glAttachShader(text_shader,f); glLinkProgram(text_shader);
    GLint ok; glGetProgramiv(text_shader,GL_LINK_STATUS,&ok); glDeleteShader(v); glDeleteShader(f);
    if (!ok) return false;
    glGenVertexArrays(1,&text_vao); glGenBuffers(1,&text_vbo);
    glBindVertexArray(text_vao); glBindBuffer(GL_ARRAY_BUFFER,text_vbo);
    glVertexAttribPointer(0,2,GL_FLOAT,GL_FALSE,8*4,(void*)0); glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,2,GL_FLOAT,GL_FALSE,8*4,(void*)(2*4)); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2,4,GL_FLOAT,GL_FALSE,8*4,(void*)(4*4)); glEnableVertexAttribArray(2);
    return true;
}

struct TextVert { float x,y,u,v; float r,g,b,a; };

void render_text(float x, float y, const char* text, float r, float g, float b, float a, bool centered=false) {
    if (!text||!*text||!text_shader||!font_tex) return;
    std::vector<TextVert> tv;
    float sx=x, sy=y;
    if (centered) {
        float w=0; float cy=sy;
        for (const char* p=text;*p;p++) {
            unsigned char ch=(unsigned char)*p;
            if (ch>=32&&ch<128) { stbtt_aligned_quad q; stbtt_GetBakedQuad(font_cdata,FONT_ATLAS_W,FONT_ATLAS_H,ch-32,&w,&cy,&q,1); }
            else w+=12.0f;
        }
        sx=x-w/2; sy=y;
    }
    float cx=sx, cy=sy;
    for (const char* p=text;*p;p++) {
        unsigned char ch=(unsigned char)*p;
        if (ch>=32&&ch<128) {
            stbtt_aligned_quad q; stbtt_GetBakedQuad(font_cdata,FONT_ATLAS_W,FONT_ATLAS_H,ch-32,&cx,&cy,&q,1);
            tv.push_back({q.x0,q.y0,q.s0,q.t0,r,g,b,a}); tv.push_back({q.x1,q.y0,q.s1,q.t0,r,g,b,a});
            tv.push_back({q.x1,q.y1,q.s1,q.t1,r,g,b,a});
            tv.push_back({q.x0,q.y0,q.s0,q.t0,r,g,b,a}); tv.push_back({q.x1,q.y1,q.s1,q.t1,r,g,b,a});
            tv.push_back({q.x0,q.y1,q.s0,q.t1,r,g,b,a});
        } else { cx += 12.0f; }
    }
    if (tv.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, text_vbo);
    glBufferData(GL_ARRAY_BUFFER, tv.size()*sizeof(TextVert), tv.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (int)tv.size());
}

void load_level(int idx) {
    current_level = idx;
    ball_pos = levels[idx].start;
    velocity = vec3(0,0,0);
    gstate = PLAYING;
    complete_timer = 0;
    level_fresh = true;
    char buf[64];
    snprintf(buf, sizeof(buf), "MarbleMania - Level %d", idx+1);
    glfwSetWindowTitle(window, buf);
}

void check_finish() {
    if (gstate != PLAYING) return;
    float dx = ball_pos.x - levels[current_level].finish.x;
    float dz = ball_pos.z - levels[current_level].finish.z;
    if (dx*dx + dz*dz < finish_r*finish_r * 0.7f) {
        gstate = LEVEL_COMPLETE;
        complete_timer = complete_delay;
    }
}

// ======================== SKYBOX ========================
GLuint skybox_tex = 0;
GLuint skybox_shader = 0;
Mesh skybox_cube_mesh;
bool skybox_ready = false;

unsigned char* load_bmp(const char* path, int* w, int* h) {
    FILE* f = nullptr; fopen_s(&f, path, "rb");
    if (!f) { fprintf(stderr,"Cant open %s\n",path); return nullptr; }
    unsigned char hdr[54]; fread(hdr,1,54,f);
    if (hdr[0]!='B'||hdr[1]!='M') { fclose(f); return nullptr; }
    *w = *(int*)&hdr[18]; *h = *(int*)&hdr[22];
    int bpp = *(short*)&hdr[28];
    int ch = bpp/8;
    unsigned char* data = new unsigned char[*w * *h * 3];
    int row_size = ((*w * ch + 3) / 4) * 4;
    unsigned char* row = new unsigned char[row_size];
    for (int y=0; y<*h; y++) {
        fread(row,1,row_size,f);
        for (int x=0; x<*w; x++) {
            data[(y**w+x)*3+0] = row[x*ch+2];
            data[(y**w+x)*3+1] = row[x*ch+1];
            data[(y**w+x)*3+2] = row[x*ch+0];
        }
    }
    delete[] row;
    fclose(f);
    return data;
}

bool load_skybox() {
    char exe_path[MAX_PATH];
    GetModuleFileNameA(NULL, exe_path, MAX_PATH);
    std::string base(exe_path);
    auto pos = base.find_last_of("\\/");
    if (pos != std::string::npos) base = base.substr(0, pos+1);
    
    const char* names[6] = {
        "Daylight Box_Right.bmp","Daylight Box_Left.bmp",
        "Daylight Box_Top.bmp","Daylight Box_Bottom.bmp",
        "Daylight Box_Front.bmp","Daylight Box_Back.bmp"};
    GLenum targets[6] = {
        GL_TEXTURE_CUBE_MAP_POSITIVE_X,GL_TEXTURE_CUBE_MAP_NEGATIVE_X,
        GL_TEXTURE_CUBE_MAP_POSITIVE_Y,GL_TEXTURE_CUBE_MAP_NEGATIVE_Y,
        GL_TEXTURE_CUBE_MAP_NEGATIVE_Z,GL_TEXTURE_CUBE_MAP_POSITIVE_Z};
    glGenTextures(1,&skybox_tex);
    glBindTexture(GL_TEXTURE_CUBE_MAP,skybox_tex);
    
    std::string dir;
    std::string prefixes[] = {base+"../../skybox/", base+"skybox/", "skybox/"};
    for (auto& p : prefixes) {
        FILE* f = nullptr; fopen_s(&f, (p+names[0]).c_str(), "rb");
        if (f) { fclose(f); dir = p; break; }
    }
    if (dir.empty()) { fprintf(stderr,"skybox dir not found\n"); return false; }
    
    bool ok = true;
    for (int i=0;i<6;i++) {
        std::string p = dir + names[i];
        int w,h; unsigned char* d = load_bmp(p.c_str(),&w,&h);
        if (!d) { ok=false; continue; }
        glTexImage2D(targets[i],0,GL_RGB,w,h,0,GL_RGB,GL_UNSIGNED_BYTE,d);
        delete[] d;
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
    if (!ok) { fprintf(stderr,"skybox load incomplete\n"); }
    return ok;
}

bool compile_skybox_shader() {
    auto c=[](GLuint t,const char* s)->GLuint{GLuint sh=glCreateShader(t);glShaderSource(sh,1,&s,nullptr);glCompileShader(sh);GLint ok;glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);if(!ok){char l[512];glGetShaderInfoLog(sh,512,nullptr,l);fprintf(stderr,"SB:%s\n",l);return 0;}return sh;};
    const char*vs="#version 330 core\nlayout(location=0)in vec3 aP;out vec2 vU;void main(){vU=aP.xy;gl_Position=vec4(aP.xy,1,1);}";
    const char*fs="#version 330 core\nin vec2 vU;uniform samplerCube uS;uniform mat3 uVR;uniform float uTanA,uAr;out vec4 F;void main(){vec3 d=normalize(vec3(vU.x*uTanA*uAr,vU.y*uTanA,-1));F=texture(uS,uVR*d);}";
    GLuint vs_h=c(GL_VERTEX_SHADER,vs),fs_h=c(GL_FRAGMENT_SHADER,fs);
    if(!vs_h||!fs_h)return false;
    skybox_shader=glCreateProgram();glAttachShader(skybox_shader,vs_h);glAttachShader(skybox_shader,fs_h);glLinkProgram(skybox_shader);
    GLint ok;glGetProgramiv(skybox_shader,GL_LINK_STATUS,&ok);glDeleteShader(vs_h);glDeleteShader(fs_h);
    return ok?true:false;
}

void gen_skybox_cube() {
    std::vector<float> v;
    auto a=[&](float x,float y){add_vert(v,{x,y,0},{0,0,0},{x,y,0});};
    a(-1,-1); a(3,-1); a(-1,3);
    build_mesh(skybox_cube_mesh, v);
}

// ======================== CAMERA ========================
void cam_update() {
    cam_center = ball_pos;
    cam_eye = cam_center + vec3(
        cam_dist * sinf(cam_theta) * cosf(cam_phi),
        cam_dist * sinf(cam_phi),
        cam_dist * cosf(cam_theta) * cosf(cam_phi)
    );
    if (cam_eye.y < 0.3f) cam_eye.y = 0.3f;
    cam_view = mat4::lookat(cam_eye, cam_center, {0,1,0});
    float ar = (float)fbW / fbH;
    cam_proj = mat4::persp(0.6f, ar, 0.1f, 50);
}

// ======================== PHYSICS ========================
void update_physics(float dt) {
    if (dt > 0.05f) dt = 0.05f;

    vec3 fwd = cam_center - cam_eye;
    fwd.y = 0;
    float fl = fwd.len();
    if (fl < 0.001f) fwd = vec3(0,0,-1); else fwd = fwd * (1.0f/fl);
    vec3 right = fwd.cross(vec3(0,1,0)).norm();

    vec3 acc(0,0,0);
    if (w_pressed) acc = acc + (fwd * accel_force);
    if (s_pressed) acc = acc + (fwd * (-accel_force * 0.5f));
    if (a_pressed) acc = acc + (right * (-accel_force * 0.7f));
    if (d_pressed) acc = acc + (right * (accel_force * 0.7f));

    velocity = (velocity + acc * dt) * powf(damping, dt * 60.0f);

    float sp = velocity.len();
    if (sp > max_speed) velocity = velocity * (max_speed / sp);

    ball_pos = ball_pos + velocity * dt;
    ball_pos.y = ball_r;

    if (ball_pos.x > world_half-1) { ball_pos.x = world_half-1; velocity.x = -velocity.x * 0.3f; }
    if (ball_pos.x < -(world_half-1)) { ball_pos.x = -(world_half-1); velocity.x = -velocity.x * 0.3f; }
    if (ball_pos.z > world_half-1) { ball_pos.z = world_half-1; velocity.z = -velocity.z * 0.3f; }
    if (ball_pos.z < -(world_half-1)) { ball_pos.z = -(world_half-1); velocity.z = -velocity.z * 0.3f; }

    if (sp > 0.05f) {
        vec3 vel_dir = velocity * (1.0f/sp);
        vec3 new_axis = vec3(0,1,0).cross(vel_dir).norm();
        ball_axis = new_axis;
        ball_angle += sp * dt / ball_r;
    }

    check_finish();
}

// ======================== RENDER ========================
void render_mesh(const Mesh& m, const mat4& model) {
    if (!m.count) return;
    mat4 mvp = cam_proj * cam_view * model;
    glUniformMatrix4fv(glGetUniformLocation(shader,"uMVP"),1,GL_FALSE,mvp.m);
    glUniformMatrix4fv(glGetUniformLocation(shader,"uM"),1,GL_FALSE,model.m);
    glBindVertexArray(m.vao);
    glDrawArrays(GL_TRIANGLES, 0, m.count);
}

void render() {
    if (!meshes_ready || !shader) return;
    cam_update();
    glViewport(0, 0, fbW, fbH);
    glClearColor(0.08f, 0.10f, 0.18f, 1);

    mat4 ball_model = mat4::trans(ball_pos) * mat4::rot(ball_angle, ball_axis);

    // ========== Main Pass ==========
    glViewport(0, 0, fbW, fbH);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(shader);

    glUniform3f(glGetUniformLocation(shader,"uVP"), cam_eye.x, cam_eye.y, cam_eye.z);

    // skybox
    if (skybox_ready) {
        glDisable(GL_DEPTH_TEST);
        mat4 sky_view = cam_view; sky_view.m[12]=0; sky_view.m[13]=0; sky_view.m[14]=0;
        glUseProgram(skybox_shader);
        glUniform1f(glGetUniformLocation(skybox_shader,"uTanA"),tanf(0.3f));
        glUniform1f(glGetUniformLocation(skybox_shader,"uAr"),(float)fbW/fbH);
        float rot[9]={sky_view.m[0],sky_view.m[1],sky_view.m[2],
            sky_view.m[4],sky_view.m[5],sky_view.m[6],
            sky_view.m[8],sky_view.m[9],sky_view.m[10]};
        glUniformMatrix3fv(glGetUniformLocation(skybox_shader,"uVR"),1,GL_FALSE,rot);
        glBindTexture(GL_TEXTURE_CUBE_MAP, skybox_tex);
        glBindVertexArray(skybox_cube_mesh.vao);
        glDrawArrays(GL_TRIANGLES,0,skybox_cube_mesh.count);
        glUseProgram(shader);
        glEnable(GL_DEPTH_TEST);
        glClear(GL_DEPTH_BUFFER_BIT);
    } else {
        glDisable(GL_DEPTH_TEST);
        glUniform3f(glGetUniformLocation(shader,"uLD"),0,0,0);
        glUniform1f(glGetUniformLocation(shader,"uAmb"),1);
        glUniform3f(glGetUniformLocation(shader,"uCol"),1,1,1);
        render_mesh(sky_mesh, mat4::trans(vec3(cam_center.x,0,cam_center.z)));
        glEnable(GL_DEPTH_TEST);
    }

    // scene lighting
    glUniform3f(glGetUniformLocation(shader,"uLD"), -0.4f, -0.8f, -0.3f);
    glUniform1f(glGetUniformLocation(shader,"uAmb"), 0.22f);
    glUniform3f(glGetUniformLocation(shader,"uCol"), 1,1,1);

    // ground
    render_mesh(ground_mesh, mat4::id());

    // finish zone
    if (gstate == PLAYING) {
        bool pulse = (int)(glfwGetTime() * 4) % 2 == 0;
        float s = pulse ? 1.0f : 0.85f;
        glUniform3f(glGetUniformLocation(shader,"uCol"), 1,1,1);
        mat4 fm = mat4::trans(vec3(levels[current_level].finish.x, 0.008f, levels[current_level].finish.z))
            * mat4::scale(vec3(s,1,s));
        render_mesh(finish_mesh, fm);
    } else if (gstate == LEVEL_COMPLETE) {
        float t = glfwGetTime() * 6;
        float s = 1.0f + sinf(t) * 0.2f;
        glUniform3f(glGetUniformLocation(shader,"uCol"), 1,1,1);
        mat4 fm = mat4::trans(vec3(levels[current_level].finish.x, 0.008f, levels[current_level].finish.z))
            * mat4::scale(vec3(s,1,s));
        glUniform3f(glGetUniformLocation(shader,"uCol"), 0.9f, 0.85f, 0.3f);
        render_mesh(finish_mesh, fm);
    }

    // planar shadow projection (ball mesh projected onto y=0)
    if (shadow_shader) {
        glUseProgram(shadow_shader);
        float ld_len = sqrtf(0.4f*0.4f+0.8f*0.8f+0.3f*0.3f);
        float Lx = 0.4f/ld_len, Ly = 0.8f/ld_len, Lz = 0.3f/ld_len;
        mat4 P;
        P.m[0]=Ly; P.m[4]=-Lx; P.m[8]=0;   P.m[12]=0;
        P.m[1]=0;  P.m[5]=0;   P.m[9]=0;   P.m[13]=0;
        P.m[2]=0;  P.m[6]=-Lz; P.m[10]=Ly; P.m[14]=0;
        P.m[3]=0;  P.m[7]=0;   P.m[11]=0;  P.m[15]=Ly;
        mat4 shadow_model = mat4::trans(vec3(0,0.002f,0)) * P * ball_model;
        mat4 shadow_mvp = cam_proj * cam_view * shadow_model;
        glUniformMatrix4fv(glGetUniformLocation(shadow_shader,"uMVP"),1,GL_FALSE,shadow_mvp.m);
        glUniform4f(glGetUniformLocation(shadow_shader,"uColor"),0,0,0,0.35f);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glBindVertexArray(ball_mesh.vao);
        glDrawArrays(GL_TRIANGLES,0,ball_mesh.count);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glUseProgram(shader);
    }

    // ball
    if (ball_shader && ball_tex) {
        glUseProgram(ball_shader);
        mat4 mvp = cam_proj * cam_view * ball_model;
        glUniformMatrix4fv(glGetUniformLocation(ball_shader,"uMVP"),1,GL_FALSE,mvp.m);
        glUniformMatrix4fv(glGetUniformLocation(ball_shader,"uM"),1,GL_FALSE,ball_model.m);
        glUniform3f(glGetUniformLocation(ball_shader,"uVP"),cam_eye.x,cam_eye.y,cam_eye.z);
        glUniform3f(glGetUniformLocation(ball_shader,"uLD"),-0.4f,-0.8f,-0.3f);
        glUniform1f(glGetUniformLocation(ball_shader,"uAmb"),0.7f);
        glUniform3f(glGetUniformLocation(ball_shader,"uCol"),1,1,1);
        float mn[9]={ball_model.m[0],ball_model.m[1],ball_model.m[2],
            ball_model.m[4],ball_model.m[5],ball_model.m[6],
            ball_model.m[8],ball_model.m[9],ball_model.m[10]};
        glUniformMatrix3fv(glGetUniformLocation(ball_shader,"uMN"),1,GL_FALSE,mn);
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,ball_tex);
        glUniform1i(glGetUniformLocation(ball_shader,"uTex"),0);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,ball_norm);
        glUniform1i(glGetUniformLocation(ball_shader,"uNMap"),1);
        glBindVertexArray(ball_mesh.vao);
        glDrawArrays(GL_TRIANGLES,0,ball_mesh.count);
        glUseProgram(shader);
    }

    glDisable(GL_DEPTH_TEST);

    // HUD text
    if (font_ready) {
        if (need_font_rebake) bake_font(24);
        glUseProgram(text_shader);
        float ar = (float)fbW/fbH;
        mat4 ortho; ortho.m[0]=2.0f/fbW; ortho.m[5]=-2.0f/fbH; ortho.m[10]=1; ortho.m[12]=-1; ortho.m[13]=1; ortho.m[15]=1;
        glUniformMatrix4fv(glGetUniformLocation(text_shader,"uP"),1,GL_FALSE,ortho.m);
        glBindTexture(GL_TEXTURE_2D, font_tex);
        glBindVertexArray(text_vao);
        char buf[64];
        snprintf(buf,sizeof(buf),"Level %d", current_level+1);
        render_text(20, 20, buf, 0.7f, 0.7f, 0.9f, 1);
        snprintf(buf,sizeof(buf),"W/S/A/D = Steuern  Maus = Kamera  R = Reset  ESC = Maus");
        render_text(20, fbH-40, buf, 0.4f, 0.4f, 0.55f, 1);
        if (gstate == LEVEL_COMPLETE) {
            char buf2[64];
            snprintf(buf2,sizeof(buf2),"LEVEL %d GESCHAFFT!", current_level+1);
            render_text((float)fbW/2, (float)fbH/2-20, buf2, 1, 0.9f, 0.3f, 1, true);
            float rem = complete_timer;
            snprintf(buf2,sizeof(buf2),"Weiter in %.0f...", rem);
            render_text((float)fbW/2, (float)fbH/2+15, buf2, 0.8f, 0.8f, 0.8f, 1, true);
        }
        glUseProgram(shader);
    }
}

// Mouse state for FPS-style camera
bool mouse_captured = true;
double last_mx = 0, last_my = 0;
bool first_mouse = true;

void toggle_mouse() {
    mouse_captured = !mouse_captured;
    if (mouse_captured) {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        first_mouse = true;
    } else {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
}

// ======================== INPUT ========================
void on_key(GLFWwindow*, int key, int, int action, int mods) {
    if (key == GLFW_KEY_W || key == GLFW_KEY_UP) w_pressed = (action == GLFW_PRESS || action == GLFW_REPEAT);
    if (key == GLFW_KEY_S || key == GLFW_KEY_DOWN) s_pressed = (action == GLFW_PRESS || action == GLFW_REPEAT);
    if (key == GLFW_KEY_A || key == GLFW_KEY_LEFT) a_pressed = (action == GLFW_PRESS || action == GLFW_REPEAT);
    if (key == GLFW_KEY_D || key == GLFW_KEY_RIGHT) d_pressed = (action == GLFW_PRESS || action == GLFW_REPEAT);
    if (key == GLFW_KEY_R && action == GLFW_PRESS) load_level(current_level);
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        if (mouse_captured) toggle_mouse();
        else glfwSetWindowShouldClose(window, 1);
    }
}

void on_cursor(GLFWwindow*, double x, double y) {
    if (!mouse_captured) return;
    if (first_mouse) { last_mx = x; last_my = y; first_mouse = false; return; }
    double dx = x - last_mx, dy = y - last_my;
    last_mx = x; last_my = y;
    cam_theta += (float)dx * 0.005f;
    cam_phi += (float)dy * 0.005f;
    if (cam_phi > 1.4f) cam_phi = 1.4f;
    if (cam_phi < 0.1f) cam_phi = 0.1f;
}

void on_mouse(GLFWwindow*, int button, int action, int) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS && !mouse_captured) toggle_mouse();
}

void on_scroll(GLFWwindow*, double, double dy) {
    cam_dist *= (float)(1.0 - dy * 0.06);
    if (cam_dist < 3) cam_dist = 3;
    if (cam_dist > 40) cam_dist = 40;
}

// ======================== MAIN ========================
int main() {
    if (!glfwInit()) { fprintf(stderr,"glfwInit failed\n"); return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);

    window = glfwCreateWindow(fbW, fbH, "MarbleMania", nullptr, nullptr);
    if (!window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (glewInit() != GLEW_OK) { fprintf(stderr,"glewInit failed\n"); return -1; }
    if (!compile_shader()) { fprintf(stderr,"shader failed\n"); return -1; }
    init_shadow();

    glfwGetFramebufferSize(window, &fbW, &fbH);
    gen_meshes();
    gen_skybox_cube();
    if (compile_skybox_shader() && load_skybox()) {
        glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
        skybox_ready = true;
    }
    else fprintf(stderr,"skybox not loaded, using gradient sky\n");
    gen_ball_tex();
    if (!compile_ball_shader()) fprintf(stderr,"ball shader failed\n");
    if (!init_font()) { fprintf(stderr,"font init failed - no text overlay\n"); }
    else { font_ready = true; need_font_rebake = true; }
    load_level(0);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    glfwSetKeyCallback(window, on_key);
    glfwSetCursorPosCallback(window, on_cursor);
    glfwSetMouseButtonCallback(window, on_mouse);
    glfwSetScrollCallback(window, on_scroll);
    glfwSetFramebufferSizeCallback(window, [](GLFWwindow*,int w,int h){fbW=w;fbH=h;});

    double last = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = (float)(now - last);
        last = now;

        if (gstate == LEVEL_COMPLETE) {
            complete_timer -= dt;
            if (complete_timer <= 0) {
                int next = (current_level + 1);
                if (next >= num_levels) { load_level(0); }
                else { load_level(next); }
            }
        }
        update_physics(dt);
        render();
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
    return 0;
}
