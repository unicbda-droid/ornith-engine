#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include <string>
#include <fstream>
#include <algorithm>
#include <chrono>
#include <deque>
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_glfw.h"
#include "engine/Math.h"
#include "engine/Shader.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include "stb_truetype.h"

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"

#pragma comment(lib, "opengl32.lib")

// ── Window ────────────────────────────────────────────────
static GLFWwindow* window = nullptr;
static int fbW = 1280, fbH = 720;
static bool w_pressed=false,s_pressed=false,a_pressed=false,d_pressed=false;

// ── Camera ────────────────────────────────────────────────
static float cam_theta = 0, cam_phi = 0.45f, cam_dist = 4;
static vec3 cam_eye, cam_center, cam_view_dir;
static mat4 cam_view, cam_proj;
static bool cam_dragging = false;
static double cam_last_x, cam_last_y;

void cam_update(vec3 target) {
    cam_center = target;
    cam_eye = cam_center + vec3(
        cam_dist*sinf(cam_theta)*cosf(cam_phi),
        cam_dist*sinf(cam_phi),
        cam_dist*cosf(cam_theta)*cosf(cam_phi));
    if (cam_eye.y < 0.3f) cam_eye.y = 0.3f;
    cam_view = mat4::lookat(cam_eye, cam_center, {0,1,0});
    cam_view_dir = (cam_center - cam_eye).norm();
    float ar = (float)fbW/fbH;
    cam_proj = mat4::persp(0.6f, ar, 0.1f, 150);
}

// ── Character data ────────────────────────────────────────
static cgltf_data* g_data = nullptr;
static int g_num_bones = 0;
static mat4* g_bone_world = nullptr;
static mat4* g_bone_skin = nullptr;
static mat4* g_bone_invbind = nullptr;
static int* g_bone_parent = nullptr;
static cgltf_node* g_armature_node = nullptr;
static bool g_has_skin = false;

// Animation state
static float anim_time = 0;
static int cur_anim = 0;
static float char_rot = 0, char_rot_target = 0;
static vec3 char_pos(0,0,0);

// ── Shaders ──────────────────────────────────────────────
static GLuint shader = 0;
static GLuint char_shader = 0;
static GLuint text_shader = 0;
static GLuint ui_shader = 0;
static GLuint shadow_shader = 0;

// ── Mesh data ────────────────────────────────────────────
struct Mesh { GLuint vao=0, vbo=0; int count=0; };
static Mesh sky_dome_mesh, ground_mesh, shadow_mesh;

struct SkinMesh {
    GLuint vao=0, vbo=0, ibo=0;
    int num_indices=0, num_vertices=0;
    int material_index=0;
    bool valid=false;
};
static std::vector<SkinMesh> g_skin_meshes;

// Materials
static GLuint g_material_textures[16] = {};
static int g_material_count = 0;
static vec3 g_material_colors[16];
static std::string g_material_names[16];

// ── Font ─────────────────────────────────────────────────
static bool font_ready = false;
static GLuint font_tex = 0;
static GLuint text_vao = 0, text_vbo = 0;
static stbtt_bakedchar font_cdata[96];
static float font_px = 18;

// Ortho helper
static void ortho_mat4(float* o, int w, int h) {
    float l=0,r=(float)w,b=(float)h,t=0;
    o[0]=2/(r-l);o[1]=0;o[2]=0;o[3]=0;
    o[4]=0;o[5]=2/(t-b);o[6]=0;o[7]=0;
    o[8]=0;o[9]=0;o[10]=-1;o[11]=0;
    o[12]=(r+l)/(l-r);o[13]=(t+b)/(b-t);o[14]=0;o[15]=1;
}

// ── Shader helpers ───────────────────────────────────────
static GLuint _compile(const char* vs, const char* fs) {
    auto _c = [](GLuint s, const char* src) {
        glShaderSource(s,1,&src,0); glCompileShader(s);
        GLint ok; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
        if(!ok){char e[1024];glGetShaderInfoLog(s,1024,0,e);fprintf(stderr,"shader error: %s\n",e);}
    };
    GLuint v=glCreateShader(GL_VERTEX_SHADER); _c(v,vs);
    GLuint f=glCreateShader(GL_FRAGMENT_SHADER); _c(f,fs);
    GLuint p=glCreateProgram(); glAttachShader(p,v); glAttachShader(p,f);
    glLinkProgram(p);
    GLint ok; glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){char e[1024];glGetProgramInfoLog(p,1024,0,e);fprintf(stderr,"link error: %s\n",e); glDeleteProgram(p); glDeleteShader(v); glDeleteShader(f); return 0;}
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

// ── Load GLB ─────────────────────────────────────────────
static bool load_glb(const char* path) {
    if (g_data) { cgltf_free(g_data); g_data = nullptr; }
    cgltf_options opt = {}; cgltf_result r;
    r = cgltf_parse_file(&opt, path, &g_data);
    if (r != cgltf_result_success) { fprintf(stderr,"cgltf_parse failed: %d\n",r); return false; }
    r = cgltf_load_buffers(&opt, g_data, path);
    if (r != cgltf_result_success) { fprintf(stderr,"cgltf_load_buffers failed: %d\n",r); return false; }
    r = cgltf_validate(g_data);
    if (r != cgltf_result_success) fprintf(stderr,"cgltf_validate warning: %d\n",r);

    g_num_bones = 0; g_has_skin = false;
    g_armature_node = nullptr;

    if (g_data->skins_count > 0) {
        cgltf_skin* skin = &g_data->skins[0];
        g_num_bones = (int)skin->joints_count;
        g_has_skin = true;

        g_bone_world = new mat4[g_num_bones];
        g_bone_skin = new mat4[g_num_bones];
        g_bone_invbind = new mat4[g_num_bones];
        g_bone_parent = new int[g_num_bones];
        for (int i=0;i<g_num_bones;i++) g_bone_parent[i]=-1;
        for (int i=0;i<g_num_bones;i++) {
            cgltf_node* n = skin->joints[i];
            for (int j=0;j<g_num_bones;j++) {
                if (skin->joints[j] == n->parent) { g_bone_parent[i]=j; break; }
            }
            if (skin->inverse_bind_matrices) {
                cgltf_accessor* a = skin->inverse_bind_matrices;
                float* d = (float*)((char*)a->buffer_view->buffer->data + a->buffer_view->offset + a->offset);
                for (int c=0;c<16;c++) g_bone_invbind[i].m[c]=d[i*16+c];
            }
        }

        g_armature_node = skin->skeleton;
        if (!g_armature_node && g_num_bones>0) {
            cgltf_node* n = skin->joints[0];
            while (n->parent) n = n->parent;
            g_armature_node = n;
        }
    }

    // Load skin meshes
    g_skin_meshes.clear();
    for (size_t ni=0; ni<g_data->nodes_count; ni++) {
        cgltf_node* node = &g_data->nodes[ni];
        if (!node->mesh) continue;
        cgltf_mesh* mesh = node->mesh;
        for (size_t pi=0; pi<mesh->primitives_count; pi++) {
            cgltf_primitive* prim = &mesh->primitives[pi];
            cgltf_accessor* pos = nullptr, *norm = nullptr, *tex = nullptr, *idx = nullptr;
            cgltf_accessor* joints = nullptr, *weights = nullptr;
            for (size_t ai=0; ai<prim->attributes_count; ai++) {
                cgltf_attribute* a = &prim->attributes[ai];
                if (a->type == cgltf_attribute_type_position) pos = a->data;
                else if (a->type == cgltf_attribute_type_normal) norm = a->data;
                else if (a->type == cgltf_attribute_type_texcoord) tex = a->data;
                else if (a->type == cgltf_attribute_type_joints) joints = a->data;
                else if (a->type == cgltf_attribute_type_weights) weights = a->data;
            }
            idx = prim->indices;
            if (!pos) continue;
            int nv = (int)pos->count;
            float* pd = (float*)((char*)pos->buffer_view->buffer->data + pos->buffer_view->offset + pos->offset);
            float* nd = norm ? (float*)((char*)norm->buffer_view->buffer->data + norm->buffer_view->offset + norm->offset) : nullptr;
            float* td = tex ? (float*)((char*)tex->buffer_view->buffer->data + tex->buffer_view->offset + tex->offset) : nullptr;
            float* jd = joints ? (float*)((char*)joints->buffer_view->buffer->data + joints->buffer_view->offset + joints->offset) : nullptr;
            float* wd = weights ? (float*)((char*)weights->buffer_view->buffer->data + weights->buffer_view->offset + weights->offset) : nullptr;

            // Decode joints: stored as u8 or u16 in glTF, not float
            int joint_component_size = 0;
            void* joint_src = nullptr;
            if (joints) {
                joint_src = (char*)joints->buffer_view->buffer->data + joints->buffer_view->offset + joints->offset;
                if (joints->component_type == cgltf_component_type_r_8u) joint_component_size = 1;
                else if (joints->component_type == cgltf_component_type_r_16u) joint_component_size = 2;
            }
            // Decode weights: typically float, but could be u8 normalized
            int weight_component_size = 0;
            void* weight_src = nullptr;
            if (weights) {
                weight_src = (char*)weights->buffer_view->buffer->data + weights->buffer_view->offset + weights->offset;
                if (weights->component_type == cgltf_component_type_r_32f) weight_component_size = 4;
                else if (weights->component_type == cgltf_component_type_r_8u) weight_component_size = 1;
                else if (weights->component_type == cgltf_component_type_r_16u) weight_component_size = 2;
            }

            int ni2 = idx ? (int)idx->count : nv;
            std::vector<unsigned short> idx_copy;
            if (idx) {
                char* src = (char*)idx->buffer_view->buffer->data + idx->buffer_view->offset + idx->offset;
                idx_copy.resize(ni2);
                if (idx->component_type == cgltf_component_type_r_16u) {
                    memcpy(idx_copy.data(), src, ni2*2);
                } else if (idx->component_type == cgltf_component_type_r_8u) {
                    for (int i=0;i<ni2;i++) idx_copy[i] = ((unsigned char*)src)[i];
                } else if (idx->component_type == cgltf_component_type_r_32u) {
                    unsigned int* sp = (unsigned int*)src;
                    for (int i=0;i<ni2;i++) idx_copy[i] = (unsigned short)sp[i];
                }
            } else {
                idx_copy.resize(ni2);
                for (int i=0;i<ni2;i++) idx_copy[i]=i;
            }

            int mat_idx = prim->material ? (int)cgltf_material_index(g_data, prim->material) : 0;

            // Build VBO
            std::vector<float> vd(nv * 16);
            for (int vi=0; vi<nv; vi++) {
                vd[vi*16+0]=pd[vi*3+0]; vd[vi*16+1]=pd[vi*3+1]; vd[vi*16+2]=pd[vi*3+2];
                if (nd) { vd[vi*16+3]=nd[vi*3+0]; vd[vi*16+4]=nd[vi*3+1]; vd[vi*16+5]=nd[vi*3+2]; }
                if (td) { vd[vi*16+6]=td[vi*2+0]; vd[vi*16+7]=td[vi*2+1]; }
                // Joints: u8 or u16 → float
                if (joint_src && joint_component_size==1) {
                    unsigned char* js = (unsigned char*)joint_src;
                    vd[vi*16+8]=(float)js[vi*4+0]; vd[vi*16+9]=(float)js[vi*4+1];
                    vd[vi*16+10]=(float)js[vi*4+2]; vd[vi*16+11]=(float)js[vi*4+3];
                } else if (joint_src && joint_component_size==2) {
                    unsigned short* js = (unsigned short*)joint_src;
                    vd[vi*16+8]=(float)js[vi*4+0]; vd[vi*16+9]=(float)js[vi*4+1];
                    vd[vi*16+10]=(float)js[vi*4+2]; vd[vi*16+11]=(float)js[vi*4+3];
                }
                // Weights: float, u8 normalized, or u16 normalized
                if (weight_src && weight_component_size==4) {
                    float* ws = (float*)weight_src;
                    vd[vi*16+12]=ws[vi*4+0]; vd[vi*16+13]=ws[vi*4+1];
                    vd[vi*16+14]=ws[vi*4+2]; vd[vi*16+15]=ws[vi*4+3];
                } else if (weight_src && weight_component_size==1) {
                    unsigned char* ws = (unsigned char*)weight_src;
                    vd[vi*16+12]=ws[vi*4+0]/255.0f; vd[vi*16+13]=ws[vi*4+1]/255.0f;
                    vd[vi*16+14]=ws[vi*4+2]/255.0f; vd[vi*16+15]=ws[vi*4+3]/255.0f;
                } else if (weight_src && weight_component_size==2) {
                    unsigned short* ws = (unsigned short*)weight_src;
                    vd[vi*16+12]=ws[vi*4+0]/65535.0f; vd[vi*16+13]=ws[vi*4+1]/65535.0f;
                    vd[vi*16+14]=ws[vi*4+2]/65535.0f; vd[vi*16+15]=ws[vi*4+3]/65535.0f;
                }
            }

            // Debug: print first 3 vertices' data
            fprintf(stderr,"debug v[0] joints: %.0f,%.0f,%.0f,%.0f  weights: %.4f,%.4f,%.4f,%.4f  pos: %.4f,%.4f,%.4f\n",
                vd[8],vd[9],vd[10],vd[11], vd[12],vd[13],vd[14],vd[15], vd[0],vd[1],vd[2]);
            if (nv>2) fprintf(stderr,"debug v[2] joints: %.0f,%.0f,%.0f,%.0f  weights: %.4f,%.4f,%.4f,%.4f  pos: %.4f,%.4f,%.4f\n",
                vd[40],vd[41],vd[42],vd[43], vd[44],vd[45],vd[46],vd[47], vd[32],vd[33],vd[34]);

            GLuint vao,vbo,ibo;
            glGenVertexArrays(1,&vao); glGenBuffers(1,&vbo); glGenBuffers(1,&ibo);
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER,vbo);
            glBufferData(GL_ARRAY_BUFFER,nv*16*4,vd.data(),GL_STATIC_DRAW);
            glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,64,(void*)0); glEnableVertexAttribArray(0);
            glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,64,(void*)12); glEnableVertexAttribArray(1);
            glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,64,(void*)24); glEnableVertexAttribArray(2);
            if (joint_src) { glVertexAttribPointer(3,4,GL_FLOAT,GL_FALSE,64,(void*)32); glEnableVertexAttribArray(3); }
            if (weight_src) { glVertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,64,(void*)48); glEnableVertexAttribArray(4); }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ibo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER,ni2*2,idx_copy.data(),GL_STATIC_DRAW);

            SkinMesh sm;
            sm.vao=vao; sm.vbo=vbo; sm.ibo=ibo;
            sm.num_indices=ni2; sm.num_vertices=nv;
            sm.material_index=mat_idx; sm.valid=true;
            g_skin_meshes.push_back(sm);

            fprintf(stderr,"skin mesh: %d verts, %d indices, mat=%d  joint_comp=%d weight_comp=%d\n",
                nv, ni2, mat_idx, joint_component_size, weight_component_size);
        }
    }

    // Load textures
    for (int mi=0; mi<16; mi++) g_material_textures[mi]=0;
    g_material_count = g_data->materials_count < 16 ? (int)g_data->materials_count : 16;
    for (int mi=0; mi<g_material_count; mi++) {
        g_material_colors[mi] = vec3(0.9f,0.85f,0.8f);
        g_material_names[mi] = g_data->materials[mi].name ? g_data->materials[mi].name : "?";
    }

    // Create a 1x1 white fallback texture
    GLuint fallback_tex;
    glGenTextures(1,&fallback_tex);
    glBindTexture(GL_TEXTURE_2D,fallback_tex);
    unsigned char white[4]={255,255,255,255};
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,white);

    for (int mi=0; mi<g_material_count; mi++) {
        cgltf_material* mat = &g_data->materials[mi];
        cgltf_image* img = nullptr;
        if (mat->pbr_metallic_roughness.base_color_texture.texture &&
            mat->pbr_metallic_roughness.base_color_texture.texture->image)
            img = mat->pbr_metallic_roughness.base_color_texture.texture->image;

        if (!img && mat->normal_texture.texture && mat->normal_texture.texture->image)
            img = mat->normal_texture.texture->image;

        if (img && img->buffer_view && img->buffer_view->buffer->data) {
            unsigned char* src = (unsigned char*)img->buffer_view->buffer->data + img->buffer_view->offset;
            int len = (int)img->buffer_view->size;
            int w,h,n;
            unsigned char* pixels = stbi_load_from_memory(src,len,&w,&h,&n,4);
            if (pixels) {
                glGenTextures(1,&g_material_textures[mi]);
                glBindTexture(GL_TEXTURE_2D,g_material_textures[mi]);
                glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                glGenerateMipmap(GL_TEXTURE_2D);
                stbi_image_free(pixels);
            } else {
                g_material_textures[mi] = fallback_tex;
            }
        } else {
            g_material_textures[mi] = fallback_tex;
        }
    }
    for (int mi=0; mi<16; mi++)
        if (!g_material_textures[mi]) g_material_textures[mi] = fallback_tex;

    return true;
}

// ── Skin compute ─────────────────────────────────────────
void compute_skin() {
    if (!g_has_skin) return;
    cgltf_skin* skin = &g_data->skins[0];

    mat4 arm_world = mat4::id();
    if (g_armature_node) {
        cgltf_node* a = g_armature_node;
        float qx=a->rotation[0],qy=a->rotation[1],qz=a->rotation[2],qw=a->rotation[3];
        float xx=qx*qx,yy=qy*qy,zz=qz*qz;
        float xy=qx*qy,xz=qx*qz,xw=qx*qw;
        float yz=qy*qz,yw=qy*qw,zw=qz*qw;
        arm_world.m[0]=1-2*(yy+zz);arm_world.m[4]=2*(xy-zw);arm_world.m[8]=2*(xz+yw);
        arm_world.m[1]=2*(xy+zw);arm_world.m[5]=1-2*(xx+zz);arm_world.m[9]=2*(yz-xw);
        arm_world.m[2]=2*(xz-yw);arm_world.m[6]=2*(yz+xw);arm_world.m[10]=1-2*(xx+yy);
        arm_world.m[12]=a->translation[0];arm_world.m[13]=a->translation[1];arm_world.m[14]=a->translation[2];
        float sx=a->scale[0],sy=a->scale[1],sz=a->scale[2];
        for (int c=0;c<3;c++){arm_world.m[c]*=sx;arm_world.m[4+c]*=sy;arm_world.m[8+c]*=sz;}
    }

    for (int i=0;i<g_num_bones;i++) {
        cgltf_node* node = skin->joints[i];
        float qx=node->rotation[0],qy=node->rotation[1],qz=node->rotation[2],qw=node->rotation[3];
        float xx=qx*qx,yy=qy*qy,zz=qz*qz;
        float xy=qx*qy,xz=qx*qz,xw=qx*qw;
        float yz=qy*qz,yw=qy*qw,zw=qz*qw;
        mat4 local = mat4::id();
        local.m[0]=1-2*(yy+zz);local.m[4]=2*(xy-zw);local.m[8]=2*(xz+yw);
        local.m[1]=2*(xy+zw);local.m[5]=1-2*(xx+zz);local.m[9]=2*(yz-xw);
        local.m[2]=2*(xz-yw);local.m[6]=2*(yz+xw);local.m[10]=1-2*(xx+yy);
        local.m[12]=node->translation[0];local.m[13]=node->translation[1];local.m[14]=node->translation[2];
        float sx=node->scale[0],sy=node->scale[1],sz=node->scale[2];
        for (int c=0;c<3;c++){local.m[c]*=sx;local.m[4+c]*=sy;local.m[8+c]*=sz;}

        int pi = g_bone_parent[i];
        if (pi >= 0) g_bone_world[i] = g_bone_world[pi] * local;
        else g_bone_world[i] = arm_world * local;
        g_bone_skin[i] = g_bone_world[i] * g_bone_invbind[i];
    }
    // Debug first bone_skin[0]
    fprintf(stderr,"debug compute_skin: bone_skin[0]=[%.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f]\n",
        g_bone_skin[0].m[0],g_bone_skin[0].m[1],g_bone_skin[0].m[2],g_bone_skin[0].m[3],
        g_bone_skin[0].m[4],g_bone_skin[0].m[5],g_bone_skin[0].m[6],g_bone_skin[0].m[7],
        g_bone_skin[0].m[8],g_bone_skin[0].m[9],g_bone_skin[0].m[10],g_bone_skin[0].m[11],
        g_bone_skin[0].m[12],g_bone_skin[0].m[13],g_bone_skin[0].m[14],g_bone_skin[0].m[15]);
    fprintf(stderr,"debug compute_skin: g_num_bones=%d g_armature_node=%p\n",g_num_bones,g_armature_node);
}

// ── Animation update ─────────────────────────────────────
void update_animation(float dt, int dir) {
    if (!g_data || !g_data->animations_count) { compute_skin(); return; }
    int idx = cur_anim;
    if (idx >= (int)g_data->animations_count) idx = 0;
    cgltf_animation* anim = &g_data->animations[idx];
    float max_t = 0;
    for (int i=0;i<(int)anim->samplers_count;i++) {
        cgltf_accessor* in = anim->samplers[i].input;
        float* td = (float*)((char*)in->buffer_view->buffer->data+in->buffer_view->offset+in->offset);
        int cnt = (int)in->count;
        float c = (cnt>=2) ? td[cnt-2] : td[cnt-1];
        if (c>max_t) max_t=c;
    }

    anim_time += dt * dir;
    if (max_t > 0.001f) {
        anim_time = fmodf(anim_time, max_t);
        if (anim_time < 0) anim_time += max_t;
    } else { if (anim_time < 0) anim_time = 0; }

    float arm_save[10]={};
    if (g_armature_node) {
        arm_save[0]=g_armature_node->translation[0];arm_save[1]=g_armature_node->translation[1];arm_save[2]=g_armature_node->translation[2];
        arm_save[3]=g_armature_node->rotation[0];arm_save[4]=g_armature_node->rotation[1];arm_save[5]=g_armature_node->rotation[2];arm_save[6]=g_armature_node->rotation[3];
        arm_save[7]=g_armature_node->scale[0];arm_save[8]=g_armature_node->scale[1];arm_save[9]=g_armature_node->scale[2];
    }

    for (int i=0;i<(int)g_data->nodes_count;i++) {
        cgltf_node* n = &g_data->nodes[i];
        n->translation[0]=n->translation[1]=n->translation[2]=0;
        n->rotation[0]=n->rotation[1]=n->rotation[2]=0;n->rotation[3]=1;
        n->scale[0]=n->scale[1]=1;n->scale[2]=1;
    }

    if (g_armature_node) {
        g_armature_node->translation[0]=arm_save[0];g_armature_node->translation[1]=arm_save[1];g_armature_node->translation[2]=arm_save[2];
        g_armature_node->rotation[0]=arm_save[3];g_armature_node->rotation[1]=arm_save[4];g_armature_node->rotation[2]=arm_save[5];g_armature_node->rotation[3]=arm_save[6];
        g_armature_node->scale[0]=arm_save[7];g_armature_node->scale[1]=arm_save[8];g_armature_node->scale[2]=arm_save[9];
    }

    for (int i=0;i<(int)anim->channels_count;i++) {
        cgltf_animation_channel* ch = &anim->channels[i];
        cgltf_animation_sampler* samp = ch->sampler;
        cgltf_node* target = ch->target_node;
        if (!target) continue;

        cgltf_accessor* input = samp->input;
        cgltf_accessor* output = samp->output;
        float* td = (float*)((char*)input->buffer_view->buffer->data+input->buffer_view->offset+input->offset);
        float* vd = (float*)((char*)output->buffer_view->buffer->data+output->buffer_view->offset+output->offset);
        int cnt = (int)input->count;

        int idx2 = 0;
        for (int k=0;k<cnt-1;k++) {
            if (anim_time>=td[k]&&anim_time<=td[k+1]){idx2=k;break;}
            if (k==cnt-2&&anim_time>td[k+1])idx2=k;
        }
        float t0=td[idx2],t1=td[idx2+1<cnt?idx2+1:idx2];
        float frac = (t1>t0)?(anim_time-t0)/(t1-t0):0;

        if (ch->target_path == cgltf_animation_path_type_translation) {
            int vo=idx2*3;
            target->translation[0]=vd[vo]+(vd[vo+3]-vd[vo])*frac;
            target->translation[1]=vd[vo+1]+(vd[vo+4]-vd[vo+1])*frac;
            target->translation[2]=vd[vo+2]+(vd[vo+5]-vd[vo+2])*frac;
        } else if (ch->target_path == cgltf_animation_path_type_rotation) {
            int vo=idx2*4;
            float ix=vd[vo]+(vd[vo+4]-vd[vo])*frac;
            float iy=vd[vo+1]+(vd[vo+5]-vd[vo+1])*frac;
            float iz=vd[vo+2]+(vd[vo+6]-vd[vo+2])*frac;
            float iw=vd[vo+3]+(vd[vo+7]-vd[vo+3])*frac;
            float il=sqrtf(ix*ix+iy*iy+iz*iz+iw*iw);
            if(il>0.0001f){il=1.0f/il;ix*=il;iy*=il;iz*=il;iw*=il;}
            target->rotation[0]=ix;target->rotation[1]=iy;
            target->rotation[2]=iz;target->rotation[3]=iw;
        } else if (ch->target_path == cgltf_animation_path_type_scale) {
            int vo=idx2*3;
            target->scale[0]=vd[vo]+(vd[vo+3]-vd[vo])*frac;
            target->scale[1]=vd[vo+1]+(vd[vo+4]-vd[vo+1])*frac;
            target->scale[2]=vd[vo+2]+(vd[vo+5]-vd[vo+2])*frac;
        }
    }
    compute_skin();
}

// ── Render helpers ───────────────────────────────────────
void render_mesh(const Mesh& m, const mat4& model) {
    if (!m.count) return;
    mat4 mvp = cam_proj * cam_view * model;
    glUniformMatrix4fv(glGetUniformLocation(shader,"uMVP"),1,GL_FALSE,mvp.m);
    glUniformMatrix4fv(glGetUniformLocation(shader,"uM"),1,GL_FALSE,model.m);
    glBindVertexArray(m.vao);
    glDrawArrays(GL_TRIANGLES,0,m.count);
}

void render_character() {
    if (!char_shader || !g_has_skin || g_num_bones<1) {
        fprintf(stderr,"render_character: skip\n");
        return;
    }
    glUseProgram(char_shader);
    GLenum gerr;
    while((gerr=glGetError())!=GL_NO_ERROR)fprintf(stderr,"GLERR post-use: 0x%x\n",gerr);

    int nb = g_num_bones > 80 ? 80 : g_num_bones;
    float bone_uniforms[80*16] = {0};
    for (int i=0; i<nb; i++) {
        for (int c=0; c<4; c++) {
            bone_uniforms[i*16 + c*4 + 0] = g_bone_skin[i].m[c*4+0];
            bone_uniforms[i*16 + c*4 + 1] = g_bone_skin[i].m[c*4+1];
            bone_uniforms[i*16 + c*4 + 2] = g_bone_skin[i].m[c*4+2];
            bone_uniforms[i*16 + c*4 + 3] = g_bone_skin[i].m[c*4+3];
        }
    }
    GLint uloc = glGetUniformLocation(char_shader,"uBones");
    if (uloc>=0) glUniformMatrix4fv(uloc,nb,GL_FALSE,bone_uniforms);
    while((gerr=glGetError())!=GL_NO_ERROR)fprintf(stderr,"GLERR bones: 0x%x\n",gerr);

    mat4 char_model = mat4::trans(char_pos) * mat4::rot(char_rot, vec3(0,1,0));
    mat4 mvp = cam_proj * cam_view * char_model;
    uloc = glGetUniformLocation(char_shader,"uMVP");
    if (uloc>=0) glUniformMatrix4fv(uloc,1,GL_FALSE,mvp.m);
    while((gerr=glGetError())!=GL_NO_ERROR)fprintf(stderr,"GLERR mvp: 0x%x\n",gerr);
    vec3 light_dir = vec3(0.2f,0.6f,-0.3f).norm();
    uloc = glGetUniformLocation(char_shader,"uLD");
    if (uloc>=0) glUniform3fv(uloc,1,&light_dir.x);
    while((gerr=glGetError())!=GL_NO_ERROR)fprintf(stderr,"GLERR ld: 0x%x\n",gerr);

    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);

    for (auto& sm : g_skin_meshes) {
        if (!sm.valid) continue;
        // Bind texture for this material
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, g_material_textures[sm.material_index]);
        glUniform1i(glGetUniformLocation(char_shader, "uTex"), 0);
        glBindVertexArray(sm.vao);
        glDrawElements(GL_TRIANGLES, sm.num_indices, GL_UNSIGNED_SHORT, 0);
        while((gerr=glGetError())!=GL_NO_ERROR)fprintf(stderr,"GLERR draw: 0x%x\n",gerr);
    }

    glUseProgram(shader);
}

void render_text(float x,float y,const char* text,vec3 col,float alpha=1) {
    if (!font_ready||!text_shader) return;
    struct TV{float px,py,tu,tv;};
    std::vector<TV> verts;
    float ox=x;
    while(*text){
        if(*text=='\n'){x=ox;y+=font_px;text++;continue;}
        if((unsigned char)*text<32){text++;continue;}
        stbtt_aligned_quad q;
        stbtt_GetBakedQuad(font_cdata,512,512,*text-32,&x,&y,&q,1);
        verts.push_back({q.x0,q.y0,q.x0/512,1-q.y1/512});
        verts.push_back({q.x1,q.y0,q.x1/512,1-q.y1/512});
        verts.push_back({q.x1,q.y1,q.x1/512,1-q.y0/512});
        verts.push_back({q.x0,q.y0,q.x0/512,1-q.y1/512});
        verts.push_back({q.x1,q.y1,q.x1/512,1-q.y0/512});
        verts.push_back({q.x0,q.y1,q.x0/512,1-q.y0/512});
        text++;
    }
    if(verts.empty())return;
    glUseProgram(text_shader);
    float om[16];ortho_mat4(om,fbW,fbH);
    glUniformMatrix4fv(glGetUniformLocation(text_shader,"uO"),1,GL_FALSE,om);
    glUniform4f(glGetUniformLocation(text_shader,"uC"),col.x,col.y,col.z,alpha);
    glUniform1i(glGetUniformLocation(text_shader,"uT"),0);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,font_tex);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(text_vao);
    glBindBuffer(GL_ARRAY_BUFFER,text_vbo);
    glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(TV),verts.data(),GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES,0,(int)verts.size());
    glDisable(GL_BLEND);
}

void draw_rect(float x,float y,float w,float h,vec3 col,float alpha=1) {
    if(!ui_shader)return;
    float verts[8]={x,y,x+w,y,x+w,y+h,x,y+h};
    glUseProgram(ui_shader);
    float om[16];ortho_mat4(om,fbW,fbH);
    glUniformMatrix4fv(glGetUniformLocation(ui_shader,"uO"),1,GL_FALSE,om);
    glUniform4f(glGetUniformLocation(ui_shader,"uC"),col.x,col.y,col.z,alpha);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(text_vao);
    glBindBuffer(GL_ARRAY_BUFFER,text_vbo);
    glBufferData(GL_ARRAY_BUFFER,8*4,verts,GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLE_FAN,0,4);
    glDisable(GL_BLEND);
}

// ── Init ─────────────────────────────────────────────────
bool init_font() {
    std::string fp = "C:/Windows/Fonts/arialbd.ttf";
    FILE* f=0; fopen_s(&f,fp.c_str(),"rb"); if(!f) return false;
    fseek(f,0,SEEK_END); long sz=ftell(f); rewind(f);
    unsigned char* ttf=(unsigned char*)malloc(sz);
    fread(ttf,1,sz,f); fclose(f);

    unsigned char* bmp=(unsigned char*)malloc(512*512);
    stbtt_BakeFontBitmap(ttf,0,font_px,bmp,512,512,32,96,font_cdata);
    free(ttf);

    glGenTextures(1,&font_tex);
    glBindTexture(GL_TEXTURE_2D,font_tex);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RED,512,512,0,GL_RED,GL_UNSIGNED_BYTE,bmp);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
    free(bmp);

    glGenVertexArrays(1,&text_vao);glGenBuffers(1,&text_vbo);
    font_ready=true;
    return true;
}

static void add_vert_9f(std::vector<float>& v, float* data) {
    for (int i=0;i<9;i++) v.push_back(data[i]);
}
static void add_vert_vec(std::vector<float>& v, vec3 p, vec3 n, vec3 c) {
    v.push_back(p.x); v.push_back(p.y); v.push_back(p.z);
    v.push_back(n.x); v.push_back(n.y); v.push_back(n.z);
    v.push_back(c.x); v.push_back(c.y); v.push_back(c.z);
}
static void build_mesh(Mesh& m, const std::vector<float>& v, int stride=9) {
    if (m.vao) glDeleteVertexArrays(1,&m.vao);
    if (m.vbo) glDeleteBuffers(1,&m.vbo);
    glGenVertexArrays(1,&m.vao); glGenBuffers(1,&m.vbo);
    glBindVertexArray(m.vao); glBindBuffer(GL_ARRAY_BUFFER,m.vbo);
    glBufferData(GL_ARRAY_BUFFER,v.size()*4,v.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,stride*4,(void*)0); glEnableVertexAttribArray(0);
    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,stride*4,(void*)(3*4)); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,stride*4,(void*)(6*4)); glEnableVertexAttribArray(2);
    m.count = (int)v.size()/stride;
}
void gen_ground() {
    std::vector<float> v;
    int divs = 40; float half = 20.0f, step = 2.0f*half/divs;
    float gap = 0.04f;
    vec3 col(0.85f, 0.85f, 0.88f), n(0,1,0);
    for (int x=0;x<divs;x++) for (int z=0;z<divs;z++) {
        float x0=-half+x*step+gap, x1=-half+(x+1)*step-gap;
        float z0=-half+z*step+gap, z1=-half+(z+1)*step-gap;
        add_vert_vec(v, vec3(x0,0,z0), n, col);
        add_vert_vec(v, vec3(x1,0,z0), n, col);
        add_vert_vec(v, vec3(x1,0,z1), n, col);
        add_vert_vec(v, vec3(x0,0,z0), n, col);
        add_vert_vec(v, vec3(x1,0,z1), n, col);
        add_vert_vec(v, vec3(x0,0,z1), n, col);
    }
    build_mesh(ground_mesh,v);
}
void gen_sky_dome() {
    std::vector<float> v;
    int sl=24, st=8; float r=35;
    for (int j=0;j<st;j++) {
        float t0=(float)j/st*3.14159f/2,t1=(float)(j+1)/st*3.14159f/2;
        float r0=r*sinf(t0),r1=r*sinf(t1),y0=r*cosf(t0),y1=r*cosf(t1);
        float f0=(float)j/st,f1=(float)(j+1)/st;
        vec3 top(0.05f,0.08f,0.20f),bot(0.18f,0.22f,0.38f);
        vec3 c0=top+(bot-top)*f0,c1=top+(bot-top)*f1;
        vec3 n(0,1,0);
        for (int i=0;i<sl;i++) {
            float a0=6.283185f*i/sl,a1=6.283185f*(i+1)/sl;
            vec3 p00(r0*cosf(a0),y0,r0*sinf(a0)),p01(r0*cosf(a1),y0,r0*sinf(a1));
            vec3 p10(r1*cosf(a0),y1,r1*sinf(a0)),p11(r1*cosf(a1),y1,r1*sinf(a1));
            add_vert_vec(v,p00,n,c0); add_vert_vec(v,p01,n,c0);
            add_vert_vec(v,p11,n,c1);
            add_vert_vec(v,p00,n,c0); add_vert_vec(v,p11,n,c1);
            add_vert_vec(v,p10,n,c1);
        }
    }
    build_mesh(sky_dome_mesh,v);
}
void gen_shadow_disc() {
    std::vector<float> v;
    vec3 n(0,1,0), col(0.12f,0.14f,0.18f);
    int sl=20; float r=1.0f;
    for (int i=0;i<sl;i++) {
        float a0=6.283185f*i/sl,a1=6.283185f*(i+1)/sl;
        float d0[]={0,0,0,n.x,n.y,n.z,col.x,col.y,col.z};
        float d1[]={r*cosf(a0),0,r*sinf(a0),n.x,n.y,n.z,col.x,col.y,col.z};
        float d2[]={r*cosf(a1),0,r*sinf(a1),n.x,n.y,n.z,col.x,col.y,col.z};
        add_vert_9f(v,d0); add_vert_9f(v,d1); add_vert_9f(v,d2);
    }
    build_mesh(shadow_mesh,v);
}

// ── Screenshot ───────────────────────────────────────────
static void save_bmp(const char* path, int w, int h, unsigned char* rgb) {
    FILE* f = fopen(path, "wb");
    if (!f) return;
    unsigned char hdr[54] = {0};
    hdr[0]='B'; hdr[1]='M';
    unsigned int sz = 54 + w*h*3;
    hdr[2]=sz&0xFF; hdr[3]=(sz>>8)&0xFF; hdr[4]=(sz>>16)&0xFF; hdr[5]=(sz>>24)&0xFF;
    hdr[10]=54;
    hdr[14]=40;
    *(int*)&hdr[18]=w; *(int*)&hdr[22]=h;
    hdr[26]=1; hdr[28]=24;
    fwrite(hdr,1,54,f);
    for (int y=0;y<h;y++) {
        for (int x=0;x<w;x++) {
            unsigned char* p = rgb + (y*w + x)*3;
            unsigned char bgr[3] = {p[2], p[1], p[0]};
            fwrite(bgr,1,3,f);
        }
        unsigned char pad[3]={0,0,0};
        fwrite(pad,1,(4-(w*3)%4)%4,f);
    }
    fclose(f);
    fprintf(stderr,"saved screenshot: %s (%dx%d)\n", path, w, h);
}
static int auto_screenshot_counter = 0;

// ── Callbacks ────────────────────────────────────────────
void scroll_cb(GLFWwindow*,double,double y) { cam_dist *= (y>0)?0.9f:1.1f; if(cam_dist<1)cam_dist=1; if(cam_dist>30)cam_dist=30; }
void mouse_cb(GLFWwindow*,int b,int a,int) {
    if(b==GLFW_MOUSE_BUTTON_RIGHT){cam_dragging=(a==GLFW_PRESS);glfwGetCursorPos(window,&cam_last_x,&cam_last_y);}
}
void cursor_cb(GLFWwindow*,double x,double y) {
    if(cam_dragging){
        double dx=x-cam_last_x,dy=y-cam_last_y;cam_last_x=x;cam_last_y=y;
        cam_theta-=dx*0.005f;cam_phi+=dy*0.005f;
        if(cam_phi>1.5f)cam_phi=1.5f;if(cam_phi<-0.1f)cam_phi=-0.1f;
    }
}
void key_cb(GLFWwindow* w,int key,int,int action,int) {
    if(key==GLFW_KEY_ESCAPE&&action==GLFW_PRESS)glfwSetWindowShouldClose(w,1);
    bool p = (action==GLFW_PRESS||action==GLFW_REPEAT);
    if(key==GLFW_KEY_W)w_pressed=p; if(key==GLFW_KEY_S)s_pressed=p;
    if(key==GLFW_KEY_A)a_pressed=p; if(key==GLFW_KEY_D)d_pressed=p;
}
void resize_cb(GLFWwindow*,int w,int h) { fbW=w;fbH=h;glViewport(0,0,w,h); }

// ── Main ─────────────────────────────────────────────────
int main(int argc, char** argv) {
    // Window
    if(!glfwInit())return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES,4);
    window=glfwCreateWindow(fbW,fbH,"Character7",0,0);
    if(!window){glfwTerminate();return 1;}
    glfwMakeContextCurrent(window);
    glewInit();
    glfwSetScrollCallback(window,scroll_cb);
    glfwSetMouseButtonCallback(window,mouse_cb);
    glfwSetCursorPosCallback(window,cursor_cb);
    glfwSetKeyCallback(window,key_cb);
    glfwSetFramebufferSizeCallback(window,resize_cb);
    glfwSwapInterval(0); // no vsync
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    // ImGui
    ImGui::CreateContext();
    ImGui_ImplGlfw_InitForOpenGL(window,true);
    ImGui_ImplOpenGL3_Init("#version 330 core");
    ImGui::StyleColorsDark();

    // Shaders
    const char* svs="#version 330 core\nlayout(location=0)in vec3 aP;layout(location=1)in vec3 aN;layout(location=2)in vec3 aC;uniform mat4 uMVP,uM;uniform vec3 uLD;out vec3 vN,vC,vP;void main(){vec4 wp=uM*vec4(aP,1);vP=wp.xyz;vN=mat3(transpose(inverse(uM)))*aN;vC=aC;gl_Position=uMVP*vec4(aP,1);}";
    const char* sfs="#version 330 core\nin vec3 vN,vC,vP;uniform vec3 uVP,uLD;uniform float uAmb;uniform vec3 uCol;out vec4 F;void main(){vec3 col=vC*uCol;vec3 n=normalize(vN);vec3 ld=normalize(-uLD);float df=max(dot(n,ld),0);vec3 vd=normalize(uVP-vP);vec3 rd=reflect(ld,n);float sp=pow(max(dot(vd,rd),0),64);float sh=step(0.001,df);vec3 amb=uAmb*col;vec3 dif=df*col;vec3 spe=sh*sp*vec3(0.9,0.92,0.95);F=vec4(min(amb+dif+spe,vec3(1)),1);}";
    shader = _compile(svs,sfs);

    const char* cvs="#version 330 core\nlayout(location=0)in vec3 aP;layout(location=1)in vec3 aN;layout(location=2)in vec2 aU;layout(location=3)in vec4 aJ;layout(location=4)in vec4 aW;uniform mat4 uMVP;uniform mat4 uBones[80];uniform vec3 uLD;out vec3 vN;out vec2 vU;void main(){vec4 sp=vec4(0);vec4 rp=vec4(aP,1);for(int i=0;i<4;i++){int ji=int(aJ[i]);if(ji<0||ji>=80)continue;sp+=aW[i]*(uBones[ji]*rp);}vN=mat3(transpose(inverse(uBones[0])))*aN;vU=aU;gl_Position=uMVP*sp;}";
    const char* cfs="#version 330 core\nin vec3 vN;in vec2 vU;uniform sampler2D uTex;uniform vec3 uLD;out vec4 F;void main(){vec3 n=normalize(vN);vec3 ld=normalize(-uLD);vec3 tex=texture(uTex,vU).rgb;float df=0.4+0.6*max(dot(n,ld),0);F=vec4(tex*df,1);}";
    char_shader = _compile(cvs,cfs);
    if (!char_shader) fprintf(stderr,"char_shader compile FAILED\n");
    else {
        GLint linked=0; glGetProgramiv(char_shader,GL_LINK_STATUS,&linked);
        fprintf(stderr,"char_shader validation: linked=%d prog=%u\n",linked,char_shader);
        GLint valid=0; glValidateProgram(char_shader); glGetProgramiv(char_shader,GL_VALIDATE_STATUS,&valid);
        fprintf(stderr,"char_shader validate=%d\n",valid);
    }

    const char* tvs="#version 330 core\nlayout(location=0)in vec2 aP;layout(location=1)in vec2 aU;uniform mat4 uO;out vec2 vU;void main(){vU=aU;gl_Position=uO*vec4(aP,0,1);}";
    const char* tfs="#version 330 core\nin vec2 vU;uniform sampler2D uT;uniform vec4 uC;out vec4 F;void main(){F=vec4(uC.rgb,texture(uT,vU).r*uC.a);}";
    text_shader = _compile(tvs,tfs);

    const char* uvs="#version 330 core\nlayout(location=0)in vec2 aP;uniform mat4 uO;void main(){gl_Position=uO*vec4(aP,0,1);}";
    const char* ufs="#version 330 core\nuniform vec4 uC;out vec4 F;void main(){F=uC;}";
    ui_shader = _compile(uvs,ufs);

    const char* shvs="#version 330 core\nlayout(location=0)in vec3 aP;uniform mat4 uMVP;void main(){gl_Position=uMVP*vec4(aP,1);}";
    const char* shfs="#version 330 core\nuniform vec4 uColor;out vec4 F;void main(){F=uColor;}";
    shadow_shader = _compile(shvs,shfs);

    // Procedural sky dome, ground, shadow disc
    gen_sky_dome();
    gen_ground();
    gen_shadow_disc();

    // Font
    init_font();

    // Load GLB
    const char* glb_path = argc>1 ? argv[1] : "Character7.glb";
    fprintf(stderr,"Loading %s...\n",glb_path);
    if (!load_glb(glb_path)) {
        fprintf(stderr,"Failed to load %s\n",glb_path);
        // Try "combined_character3.glb" as fallback for development
        glb_path = "combined_character3.glb";
        if (!load_glb(glb_path)) return 1;
    }

    // Profile data
    struct Snap { double physics=0, render=0, total=0; };
    std::deque<Snap> profile(120);
    size_t prof_idx = 0;

    // Main loop
    double last = glfwGetTime();
    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = (float)(now-last); last = now;

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // FPS + Profiler overlay
        {
            ImGui::SetNextWindowBgAlpha(0.35f);
            ImGui::SetNextWindowPos(ImVec2(10,10),ImGuiCond_Always);
            ImGui::Begin("##stat",nullptr,
                ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|
                ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing|
                ImGuiWindowFlags_NoNav);
            ImGui::Text("%.0f FPS (%.1f ms)", ImGui::GetIO().Framerate, 1000.0/ImGui::GetIO().Framerate);
            auto& s = profile[(prof_idx>0)?prof_idx-1:profile.size()-1];
            if (s.total>0) ImGui::Text("Physics %.2f  Render %.2f  Total %.2f ms", s.physics, s.render, s.total);
            ImGui::End();
        }

        // Character Editor
        {
            ImGui::Begin("Character Editor",nullptr,ImGuiWindowFlags_AlwaysAutoResize);
            ImGui::Text("File: %s", glb_path);
            ImGui::Text("Meshes: %zu  Bones: %d", g_skin_meshes.size(), g_num_bones);
            ImGui::Separator();

            if (ImGui::CollapsingHeader("Animation",ImGuiTreeNodeFlags_DefaultOpen)) {
                bool play=false;
                int anim_count = g_data ? (int)g_data->animations_count : 0;
                if (anim_count>0) {
                    ImGui::Checkbox("Play",&play);
                    float max_t = 5;
                    if (g_data && g_data->animations_count>0) {
                        cgltf_animation* a = &g_data->animations[0];
                        for (int i=0;i<(int)a->samplers_count;i++) {
                            cgltf_accessor* in = a->samplers[i].input;
                            float* td = (float*)((char*)in->buffer_view->buffer->data+in->buffer_view->offset+in->offset);
                            int cnt = (int)in->count;
                            float c = (cnt>=2)?td[cnt-2]:td[cnt-1];
                            if (c>max_t)max_t=c;
                        }
                    }
                    ImGui::SliderFloat("Time",&anim_time,0,max_t,"%.2fs");
                } else {
                    ImGui::Text("No animations");
                }
            }

            if (ImGui::CollapsingHeader("Info",ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::Text("Position: %.2f %.2f %.2f",char_pos.x,char_pos.y,char_pos.z);
                ImGui::Text("Rotation: %.1f deg",char_rot*180/3.14159f);
                ImGui::Text("Camera: theta=%.1f phi=%.1f dist=%.1f",cam_theta*180/3.14159f,cam_phi*180/3.14159f,cam_dist);
            }

            ImGui::Separator();
            ImGui::End();
        }

        // Physics + movement
        auto pt0 = std::chrono::high_resolution_clock::now();
        {
            if (dt>0.05f) dt=0.05f;
            float speed = 4.0f;
            vec3 input(0,0,0);
            if(w_pressed)input.z-=1;
            if(s_pressed)input.z+=1;
            if(a_pressed)input.x-=1;
            if(d_pressed)input.x+=1;
            float ilen = input.len();
            if (ilen>1) input = input*(1.0f/ilen);
            float ct=cosf(cam_theta),st=sinf(cam_theta);
            vec3 wish(input.x*ct+input.z*st,0,input.z*ct-input.x*st);

            float px=char_pos.x, pz=char_pos.z;
            if (ilen>0.01f) {
                char_pos += wish * speed * dt;
                char_rot_target = atan2f(wish.x,wish.z);
            }
            float rd = char_rot_target - char_rot;
            if (rd>3.14159f) rd-=6.28318f;
            if (rd<-3.14159f) rd+=6.28318f;
            char_rot += rd * std::min(1.0f,8.0f*dt);

            float dist = sqrtf((char_pos.x-px)*(char_pos.x-px)+(char_pos.z-pz)*(char_pos.z-pz));
            bool moving = dist > 0.001f;

            static bool stopping=false;
            if (g_data && g_data->animations_count>1) {
                if (moving) { cur_anim=1; stopping=false; }
                else if (cur_anim==1 && !stopping) stopping=true;
                else if (cur_anim==0) stopping=false;
            }
            int adir = moving ? 1 : (stopping ? 1 : 0);
            float adt = moving ? dist*0.67f : (stopping ? dt*4.0f : 0);
            if (adt>0.0001f) { update_animation(adt,adir); }
            else if (!g_data || g_data->animations_count==0) { compute_skin(); }

            if (stopping && anim_time<0.03f) {
                stopping=false;
                if (g_data && g_data->animations_count>1) cur_anim=0;
                anim_time=0;
            }
        }
        auto pt1 = std::chrono::high_resolution_clock::now();

        // Render
        cam_update(char_pos);

        glViewport(0,0,fbW,fbH);
        glClearColor(0.08f,0.10f,0.18f,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glUseProgram(shader);
        glUniform3f(glGetUniformLocation(shader,"uVP"),cam_eye.x,cam_eye.y,cam_eye.z);

        // Sky
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glUniform3f(glGetUniformLocation(shader,"uLD"),0,-1,0);
        glUniform1f(glGetUniformLocation(shader,"uAmb"),0.65f);
        glUniform3f(glGetUniformLocation(shader,"uCol"),1,1,1);
        render_mesh(sky_dome_mesh,mat4::trans(vec3(cam_center.x,0,cam_center.z)));
        glEnable(GL_CULL_FACE);
        glEnable(GL_DEPTH_TEST);

        // Scene
        glUniform3f(glGetUniformLocation(shader,"uLD"),-0.4f,-0.8f,-0.3f);
        glUniform1f(glGetUniformLocation(shader,"uAmb"),0.22f);
        glUniform3f(glGetUniformLocation(shader,"uCol"),1,1,1);
        glDisable(GL_CULL_FACE);
        render_mesh(ground_mesh,mat4::id());
        glEnable(GL_CULL_FACE);

        // Shadow
        if (shadow_shader) {
            glUseProgram(shadow_shader);
            mat4 sm = mat4::trans(vec3(char_pos.x,0.002f,char_pos.z))*mat4::scale(vec3(1.2f,1,1.2f));
            glUniformMatrix4fv(glGetUniformLocation(shadow_shader,"uMVP"),1,GL_FALSE,(cam_proj*cam_view*sm).m);
            glUniform4f(glGetUniformLocation(shadow_shader,"uColor"),0,0,0,0.3f);
            glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);
            glBindVertexArray(shadow_mesh.vao);
            glDrawArrays(GL_TRIANGLES,0,shadow_mesh.count);
            glDepthMask(GL_TRUE);glDisable(GL_BLEND);
            glUseProgram(shader);
        }

        // Character
        render_character();

        // HUD
        glDisable(GL_DEPTH_TEST);
        {
            char txt[256];
            snprintf(txt,256,"[WASD] Move  [RMB] Camera  [Scroll] Zoom");
            render_text(10,fbH-30,txt,vec3(0.6f,0.6f,0.6f),0.6f);
        }
        glEnable(GL_DEPTH_TEST);

        auto pt2 = std::chrono::high_resolution_clock::now();

        double t_phys = std::chrono::duration<double>(pt1-pt0).count()*1000;
        double t_rend = std::chrono::duration<double>(pt2-pt1).count()*1000;
        profile[prof_idx] = {t_phys, t_rend, t_phys+t_rend};
        prof_idx = (prof_idx+1)%profile.size();

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        auto_screenshot_counter++;
        if (auto_screenshot_counter == 180) {
            int w=fbW, h=fbH;
            unsigned char* pixels = (unsigned char*)malloc(w*h*3);
            glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels);
            save_bmp("screenshot_4.bmp",w,h,pixels);
            free(pixels);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwTerminate();
    return 0;
}
