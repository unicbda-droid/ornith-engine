// ======================== INCLUDES ========================
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
#include <string>
#include <map>
#include <algorithm>
#include <fstream>
#include <sstream>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

// ======================== MATH ========================
struct vec2 { float x,y; vec2(){} vec2(float x,float y):x(x),y(y){} };
struct vec3 {
    float x,y,z;
    vec3(){} vec3(float x,float y,float z):x(x),y(y),z(z){}
    vec3 operator+(vec3 r)const{return {x+r.x,y+r.y,z+r.z};}
    vec3 operator-(vec3 r)const{return {x-r.x,y-r.y,z-r.z};}
    vec3 operator*(float s)const{return {x*s,y*s,z*s};}
    vec3 operator/(float s)const{return {x/s,y/s,z/s};}
    float dot(vec3 r)const{return x*r.x+y*r.y+z*r.z;}
    vec3 cross(vec3 r)const{return {y*r.z-z*r.y,z*r.x-x*r.z,x*r.y-y*r.x};}
    float len()const{return sqrtf(x*x+y*y+z*z);}
    vec3 norm()const{float l=len();return l>0?*this/l:vec3{0,0,0};}
};
struct vec4 { float x,y,z,w; vec4(){} vec4(float x,float y,float z,float w):x(x),y(y),z(z),w(w){} };

struct mat4 {
    float m[16]={};
    mat4(){}
    static mat4 id() { mat4 r; r.m[0]=r.m[5]=r.m[10]=r.m[15]=1; return r; }
    static mat4 trans(vec3 v) { mat4 r=id(); r.m[12]=v.x; r.m[13]=v.y; r.m[14]=v.z; return r; }
    static mat4 scale(vec3 v) { mat4 r=id(); r.m[0]=v.x; r.m[5]=v.y; r.m[10]=v.z; return r; }
    static mat4 rot_x(float a) { float c=cosf(a),s=sinf(a); mat4 r=id(); r.m[5]=c; r.m[6]=s; r.m[9]=-s; r.m[10]=c; return r; }
    static mat4 rot_y(float a) { float c=cosf(a),s=sinf(a); mat4 r=id(); r.m[0]=c; r.m[2]=-s; r.m[8]=s; r.m[10]=c; return r; }
    static mat4 rot_z(float a) { float c=cosf(a),s=sinf(a); mat4 r=id(); r.m[0]=c; r.m[1]=s; r.m[4]=-s; r.m[5]=c; return r; }
    static mat4 rot_axis(float a, vec3 ax) {
        float c=cosf(a),s=sinf(a),t=1-c; vec3 n=ax.norm();
        mat4 r; r.m[0]=t*n.x*n.x+c; r.m[4]=t*n.x*n.y-s*n.z; r.m[8]=t*n.x*n.z+s*n.y;
        r.m[1]=t*n.x*n.y+s*n.z; r.m[5]=t*n.y*n.y+c; r.m[9]=t*n.y*n.z-s*n.x;
        r.m[2]=t*n.x*n.z-s*n.y; r.m[6]=t*n.y*n.z+s*n.x; r.m[10]=t*n.z*n.z+c; r.m[15]=1; r.m[3]=r.m[7]=r.m[11]=0;
        return r;
    }
    static mat4 persp(float fov,float ar,float n,float f) {
        mat4 r; float t=1.0f/tanf(fov/2);
        r.m[0]=t/ar; r.m[5]=t; r.m[10]=(f+n)/(n-f); r.m[11]=-1; r.m[14]=2*f*n/(n-f);
        return r;
    }
    static mat4 lookat(vec3 e,vec3 c,vec3 u) {
        vec3 f=(c-e).norm(),s=f.cross(u).norm(),t2=s.cross(f);
        mat4 r=id();
        r.m[0]=s.x; r.m[4]=s.y; r.m[8]=s.z;
        r.m[1]=t2.x; r.m[5]=t2.y; r.m[9]=t2.z;
        r.m[2]=-f.x; r.m[6]=-f.y; r.m[10]=-f.z;
        r.m[12]=-s.dot(e); r.m[13]=-t2.dot(e); r.m[14]=f.dot(e);
        return r;
    }
    mat4 operator*(mat4 r) const {
        mat4 res;
        for (int i=0;i<4;i++) for (int j=0;j<4;j++)
            res.m[i*4+j]=m[j]*r.m[i*4]+m[4+j]*r.m[i*4+1]+m[8+j]*r.m[i*4+2]+m[12+j]*r.m[i*4+3];
        return res;
    }
    vec3 xform(vec3 p) const {
        float x=m[0]*p.x+m[4]*p.y+m[8]*p.z+m[12];
        float y=m[1]*p.x+m[5]*p.y+m[9]*p.z+m[13];
        float z=m[2]*p.x+m[6]*p.y+m[10]*p.z+m[14];
        return {x,y,z};
    }
};

// Quaternion
struct quat {
    float x,y,z,w;
    quat():x(0),y(0),z(0),w(1){}
    quat(float x,float y,float z,float w):x(x),y(y),z(z),w(w){}
    static quat from_axis(float a, vec3 ax) {
        float s=sinf(a/2),c=cosf(a/2); vec3 n=ax.norm();
        return {n.x*s,n.y*s,n.z*s,c};
    }
    quat operator*(quat r) const {
        return {
            w*r.x + x*r.w + y*r.z - z*r.y,
            w*r.y + y*r.w + z*r.x - x*r.z,
            w*r.z + z*r.w + x*r.y - y*r.x,
            w*r.w - x*r.x - y*r.y - z*r.z
        };
    }
    quat conj() const { return {-x,-y,-z,w}; }
    float len() const { return sqrtf(x*x+y*y+z*z+w*w); }
    quat norm() const { float l=len(); return l>0?quat(x/l,y/l,z/l,w/l):quat(0,0,0,1); }
    vec3 rotate(vec3 v) const {
        quat p(v.x,v.y,v.z,0);
        quat q=*this * p * conj();
        return {q.x,q.y,q.z};
    }
    mat4 to_mat() const {
        float xx=x*x,yy=y*y,zz=z*z;
        float xy=x*y,xz=x*z,xw=x*w;
        float yz=y*z,yw=y*w,zw=z*w;
        mat4 r;
        r.m[0]=1-2*(yy+zz); r.m[4]=2*(xy-zw);   r.m[8]=2*(xz+yw);
        r.m[1]=2*(xy+zw);   r.m[5]=1-2*(xx+zz); r.m[9]=2*(yz-xw);
        r.m[2]=2*(xz-yw);   r.m[6]=2*(yz+xw);   r.m[10]=1-2*(xx+yy);
        r.m[15]=1;
        return r;
    }
    static quat lerp(quat a, quat b, float t) {
        float d=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w;
        if(d<0){b.x=-b.x;b.y=-b.y;b.z=-b.z;b.w=-b.w;d=-d;}
        float s=1-t;
        quat q(a.x*s+b.x*t,a.y*s+b.y*t,a.z*s+b.z*t,a.w*s+b.w*t);
        return q.norm();
    }
    static quat slerp(quat a, quat b, float t) {
        float d=a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w;
        if(d<0){b.x=-b.x;b.y=-b.y;b.z=-b.z;b.w=-b.w;d=-d;}
        if(d>0.999f) return lerp(a,b,t);
        float th=acosf(d),sth=sinf(th),s=sinf(th*(1-t))/sth,s2=sinf(th*t)/sth;
        return quat(a.x*s+b.x*s2,a.y*s+b.y*s2,a.z*s+b.z*s2,a.w*s+b.w*s2).norm();
    }
};

// ======================== SHADERS ========================
GLuint compile_shader(GLenum type, const char* src) {
    GLuint s=glCreateShader(type);
    glShaderSource(s,1,&src,0); glCompileShader(s);
    GLint ok; glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
    if(!ok){char l[512];glGetShaderInfoLog(s,512,0,l);fprintf(stderr,"Shader error:\n%s\n",l);}
    return s;
}

GLuint link_program(GLuint vs, GLuint fs) {
    GLuint p=glCreateProgram();
    glAttachShader(p,vs); glAttachShader(p,fs); glLinkProgram(p);
    GLint ok; glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){char l[512];glGetProgramInfoLog(p,512,0,l);fprintf(stderr,"Link error:\n%s\n",l);}
    return p;
}

GLuint make_shader(const char* vs_src, const char* fs_src) {
    GLuint vs=compile_shader(GL_VERTEX_SHADER,vs_src);
    GLuint fs=compile_shader(GL_FRAGMENT_SHADER,fs_src);
    GLuint p=link_program(vs,fs);
    glDeleteShader(vs); glDeleteShader(fs);
    return p;
}

// ======================== MESH ========================
struct SubMesh {
    std::vector<float> verts;
    std::vector<unsigned int> idx;
    GLuint vao=0,vbo=0,ibo=0;
    int num_tri=0;
    bool skinned=false;
    std::string material;
};

struct Mesh {
    std::vector<SubMesh> submeshes;
    std::string name;

    void upload() {
        for(auto& sm : submeshes) {
            glGenVertexArrays(1,&sm.vao);
            glGenBuffers(1,&sm.vbo);
            glGenBuffers(1,&sm.ibo);
            glBindVertexArray(sm.vao);
            glBindBuffer(GL_ARRAY_BUFFER,sm.vbo);
            glBufferData(GL_ARRAY_BUFFER,sm.verts.size()*4,sm.verts.data(),GL_STATIC_DRAW);
            int stride = sm.skinned ? 19 : 11;
            glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,stride*4,(void*)0); glEnableVertexAttribArray(0);
            glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,stride*4,(void*)(3*4)); glEnableVertexAttribArray(1);
            glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,stride*4,(void*)(6*4)); glEnableVertexAttribArray(2);
            glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,stride*4,(void*)(9*4)); glEnableVertexAttribArray(3);
            if(sm.skinned) {
                glVertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,stride*4,(void*)(11*4)); glEnableVertexAttribArray(4);
                glVertexAttribPointer(5,4,GL_FLOAT,GL_FALSE,stride*4,(void*)(15*4)); glEnableVertexAttribArray(5);
            }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,sm.ibo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER,sm.idx.size()*4,sm.idx.data(),GL_STATIC_DRAW);
            sm.num_tri=(int)sm.idx.size()/3;
        }
    }

    void draw(GLuint prog) {
        for(auto& sm : submeshes) {
            glBindVertexArray(sm.vao);
            glDrawElements(GL_TRIANGLES,sm.num_tri*3,GL_UNSIGNED_INT,0);
        }
    }
};

// ======================== OBJ LOADER ========================
bool load_obj(const char* path, Mesh& mesh) {
    FILE* f=fopen(path,"rb");
    if(!f){fprintf(stderr,"OBJ: cannot open %s\n",path);return false;}
    fseek(f,0,SEEK_END); long len=ftell(f); fseek(f,0,SEEK_SET);
    char* buf=(char*)malloc(len+1); fread(buf,1,len,f); fclose(f); buf[len]=0;

    std::vector<vec3> positions,normals;
    std::vector<vec2> texcoords;
    std::vector<float> verts;
    std::vector<unsigned int> idx;
    bool first_group=true;

    std::string obj_data(buf);
    free(buf);

    std::istringstream ss(obj_data);
    std::string line;
    while(std::getline(ss,line)) {
        // Trim
        while(!line.empty()&&(line[0]==' '||line[0]=='\t'||line[0]=='\r')) line.erase(0,1);
        if(line.empty()||line[0]=='#') continue;

        if(line[0]=='v' && line.length()>1 && line[1]==' ') {
            float x,y,z; sscanf(line.c_str(),"v %f %f %f",&x,&y,&z);
            positions.push_back({x,y,z});
        } else if(line[0]=='v' && line.length()>1 && line[1]=='n') {
            float x,y,z; sscanf(line.c_str(),"vn %f %f %f",&x,&y,&z);
            normals.push_back({x,y,z});
        } else if(line[0]=='v' && line.length()>1 && line[1]=='t') {
            float u,v; sscanf(line.c_str(),"vt %f %f",&u,&v);
            texcoords.push_back({u,v});
        } else if(line[0]=='g' || line[0]=='o') {
            if(!first_group && !verts.empty()) {
                SubMesh sm;
                sm.verts=verts; sm.idx=idx; sm.skinned=false;
                mesh.submeshes.push_back(sm);
                verts.clear(); idx.clear();
            }
            first_group=false;
            if(line.length()>2) mesh.name=line.substr(2);
        } else if(line[0]=='f' && line[1]==' ') {
            int va=0,ta=0,na=0,vb=0,tb=0,nb=0,vc=0,tc=0,nc=0;
            int r=sscanf(line.c_str(),"f %d/%d/%d %d/%d/%d %d/%d/%d",&va,&ta,&na,&vb,&tb,&nb,&vc,&tc,&nc);
            if(r==9) {
                // v/vt/vn
                va--; ta--; na--; vb--; tb--; nb--; vc--; tc--; nc--;
                vec3 p0=positions[va],p1=positions[vb],p2=positions[vc];
                vec3 n0=normals[na],n1=normals[nb],n2=normals[nc];
                vec2 t0=texcoords[ta],t1=texcoords[tb],t2=texcoords[tc];
                unsigned int base=(unsigned int)verts.size()/11;
                auto push=[&](vec3 p,vec3 n,vec2 t){verts.push_back(p.x);verts.push_back(p.y);verts.push_back(p.z);verts.push_back(n.x);verts.push_back(n.y);verts.push_back(n.z);verts.push_back(1);verts.push_back(1);verts.push_back(1);verts.push_back(t.x);verts.push_back(t.y);};
                push(p0,n0,t0); push(p1,n1,t1); push(p2,n2,t2);
                idx.push_back(base); idx.push_back(base+1); idx.push_back(base+2);
                // Check for quad
                int vd=0,td=0,nd=0;
                if(sscanf(line.c_str(),"f %d/%d/%d %d/%d/%d %d/%d/%d %d/%d/%d",&va,&ta,&na,&vb,&tb,&nb,&vc,&tc,&nc,&vd,&td,&nd)==12) {
                    vd--; td--; nd--;
                    vec3 p3=positions[vd],n3=normals[nd]; vec2 t3=texcoords[td];
                    push(p3,n3,t3);
                    idx.push_back(base); idx.push_back(base+2); idx.push_back(base+3);
                }
            } else if((r=sscanf(line.c_str(),"f %d//%d %d//%d %d//%d",&va,&na,&vb,&nb,&vc,&nc))==6) {
                va--; na--; vb--; nb--; vc--; nc--;
                vec3 p0=positions[va],p1=positions[vb],p2=positions[vc];
                vec3 n0=normals[na],n1=normals[nb],n2=normals[nc];
                unsigned int base=(unsigned int)verts.size()/11;
                auto push=[&](vec3 p,vec3 n){verts.push_back(p.x);verts.push_back(p.y);verts.push_back(p.z);verts.push_back(n.x);verts.push_back(n.y);verts.push_back(n.z);verts.push_back(1);verts.push_back(1);verts.push_back(1);verts.push_back(0);verts.push_back(0);};
                push(p0,n0); push(p1,n1); push(p2,n2);
                idx.push_back(base); idx.push_back(base+1); idx.push_back(base+2);
                int vd=0,nd2=0;
                if(sscanf(line.c_str(),"f %d//%d %d//%d %d//%d %d//%d",&va,&na,&vb,&nb,&vc,&nc,&vd,&nd2)==8) {
                    vd--;
                    vec3 p3=positions[vd];
                    push(p3,normals[nd2]);
                    idx.push_back(base); idx.push_back(base+2); idx.push_back(base+3);
                }
            } else if((r=sscanf(line.c_str(),"f %d %d %d",&va,&vb,&vc))==3) {
                va--; vb--; vc--;
                vec3 p0=positions[va],p1=positions[vb],p2=positions[vc];
                vec3 n=((p1-p0).cross(p2-p0)).norm();
                unsigned int base=(unsigned int)verts.size()/11;
                auto push=[&](vec3 p){verts.push_back(p.x);verts.push_back(p.y);verts.push_back(p.z);verts.push_back(n.x);verts.push_back(n.y);verts.push_back(n.z);verts.push_back(1);verts.push_back(1);verts.push_back(1);verts.push_back(0);verts.push_back(0);};
                push(p0); push(p1); push(p2);
                idx.push_back(base); idx.push_back(base+1); idx.push_back(base+2);
                int vd=0;
                if(sscanf(line.c_str(),"f %d %d %d %d",&va,&vb,&vc,&vd)==4) {
                    vd--;
                    push(positions[vd]);
                    idx.push_back(base); idx.push_back(base+2); idx.push_back(base+3);
                }
            }
        } else if(line[0]=='u' && line.substr(0,7)=="usemtl ") {
            // Start new group on material change too
            if(!verts.empty()) {
                SubMesh sm;
                sm.verts=verts; sm.idx=idx; sm.skinned=false;
                sm.material=line.substr(7);
                mesh.submeshes.push_back(sm);
                verts.clear(); idx.clear();
            }
        }
    }
    // Last group
    if(!verts.empty()) {
        SubMesh sm;
        sm.verts=verts; sm.idx=idx; sm.skinned=false;
        mesh.submeshes.push_back(sm);
    }

    fprintf(stderr,"OBJ loaded: %s (%zu positions, %zu submeshes)\n",path,positions.size(),mesh.submeshes.size());
    return !mesh.submeshes.empty();
}

// ======================== SCENE NODE ========================
struct Node {
    std::string name;
    vec3 pos{0,0,0};
    quat rot;
    vec3 scale{1,1,1};
    int parent=-1;
    std::vector<int> children;
    Mesh* mesh=nullptr;
    mat4 world;

    mat4 local_mat() const {
        mat4 t=mat4::trans(pos);
        mat4 r=rot.to_mat();
        mat4 s=mat4::scale(scale);
        return t * r * s;
    }
};

struct Scene {
    std::vector<Node> nodes;
    std::vector<Mesh> meshes;
    int root=-1;

    int add_node(const std::string& name, int parent_idx=-1) {
        Node n; n.name=name; n.parent=parent_idx;
        nodes.push_back(n);
        int idx=(int)nodes.size()-1;
        if(parent_idx>=0) nodes[parent_idx].children.push_back(idx);
        if(root<0) root=idx;
        return idx;
    }

    void compute_world(int idx, const mat4& parent_world) {
        if(idx<0||idx>=(int)nodes.size()) return;
        nodes[idx].world = parent_world * nodes[idx].local_mat();
        for(int c : nodes[idx].children)
            compute_world(c, nodes[idx].world);
    }

    void update() {
        for(int i=0;i<(int)nodes.size();i++)
            if(nodes[i].parent<0) compute_world(i, mat4::id());
    }

    int find(const std::string& name) {
        for(int i=0;i<(int)nodes.size();i++)
            if(nodes[i].name==name) return i;
        return -1;
    }
};

// ======================== ANIMATION ========================
struct KeyVec3 { float t; vec3 v; };
struct KeyQuat { float t; quat q; };

struct AnimChannel {
    int node=-1;
    std::vector<KeyVec3> trans_keys, scale_keys;
    std::vector<KeyQuat> rot_keys;
};

struct Animation {
    std::string name;
    float duration=0;
    std::vector<AnimChannel> channels;
    bool loop=true;

    void eval(float time, Scene& scene) {
        if(loop) {
            if(duration>0) time=fmodf(time,duration);
            else time=0;
        }
        for(auto& ch : channels) {
            if(ch.node<0||ch.node>=(int)scene.nodes.size()) continue;
            Node& n=scene.nodes[ch.node];
            // Translation
            if(!ch.trans_keys.empty()) {
                auto& keys=ch.trans_keys;
                int idx=0;
                for(int k=0;k<(int)keys.size()-1;k++)
                    if(time>=keys[k].t&&time<=keys[k+1].t){idx=k;break;}
                if(idx>=(int)keys.size()-1) idx=(int)keys.size()-2;
                if(idx<0) idx=0;
                float t0=keys[idx].t,t1=keys[idx+1].t;
                float frac=(t1>t0)?(time-t0)/(t1-t0):0;
                n.pos.x=keys[idx].v.x+(keys[idx+1].v.x-keys[idx].v.x)*frac;
                n.pos.y=keys[idx].v.y+(keys[idx+1].v.y-keys[idx].v.y)*frac;
                n.pos.z=keys[idx].v.z+(keys[idx+1].v.z-keys[idx].v.z)*frac;
            }
            // Rotation
            if(!ch.rot_keys.empty()) {
                auto& keys=ch.rot_keys;
                int idx=0;
                for(int k=0;k<(int)keys.size()-1;k++)
                    if(time>=keys[k].t&&time<=keys[k+1].t){idx=k;break;}
                if(idx>=(int)keys.size()-1) idx=(int)keys.size()-2;
                if(idx<0) idx=0;
                float t0=keys[idx].t,t1=keys[idx+1].t;
                float frac=(t1>t0)?(time-t0)/(t1-t0):0;
                n.rot=quat::slerp(keys[idx].q,keys[idx+1].q,frac);
            }
            // Scale
            if(!ch.scale_keys.empty()) {
                auto& keys=ch.scale_keys;
                int idx=0;
                for(int k=0;k<(int)keys.size()-1;k++)
                    if(time>=keys[k].t&&time<=keys[k+1].t){idx=k;break;}
                if(idx>=(int)keys.size()-1) idx=(int)keys.size()-2;
                if(idx<0) idx=0;
                float t0=keys[idx].t,t1=keys[idx+1].t;
                float frac=(t1>t0)?(time-t0)/(t1-t0):0;
                n.scale.x=keys[idx].v.x+(keys[idx+1].v.x-keys[idx].v.x)*frac;
                n.scale.y=keys[idx].v.y+(keys[idx+1].v.y-keys[idx].v.y)*frac;
                n.scale.z=keys[idx].v.z+(keys[idx+1].v.z-keys[idx].v.z)*frac;
            }
        }
    }
};

// ======================== SKELETON ========================
struct Bone {
    std::string name;
    int parent=-1;
    mat4 inv_bind; // inverse bind pose matrix
    mat4 world;    // current animated world matrix
    mat4 skin;     // world * inv_bind (for shader)
};

struct Skeleton {
    std::vector<Bone> bones;
    std::map<std::string,int> name_map;

    int add(const std::string& name, int parent=-1) {
        Bone b; b.name=name; b.parent=parent;
        bones.push_back(b);
        int idx=(int)bones.size()-1;
        name_map[name]=idx;
        return idx;
    }

    int find(const std::string& name) {
        auto it=name_map.find(name);
        return it!=name_map.end()?it->second:-1;
    }

    void compute_skin() {
        for(int i=0;i<(int)bones.size();i++) {
            if(bones[i].parent>=0)
                bones[i].world = bones[bones[i].parent].world * bones[i].world;
            bones[i].skin = bones[i].world * bones[i].inv_bind;
        }
    }
};

// ======================== APP ========================
struct App {
    GLFWwindow* window=nullptr;
    int fbW=0,fbH=0;
    Scene scene;
    std::vector<Animation> animations;
    Skeleton skeleton;
    float anim_time=0;
    bool playing=true;
    int current_anim=0;

    // Shaders
    GLuint flat_shader=0;
    GLuint skin_shader=0;

    // Camera controls
    vec3 cam_eye{0,2,5};
    vec3 cam_center{0,0,0};
    float cam_yaw=0,cam_pitch=-0.3f;
    double last_mx=0,last_my=0;
    bool mouse_captured=true;

    // Built-in test meshes
    Mesh cube_mesh;
    Mesh skin_mesh;
    Mesh teapot_mesh;
    int teapot_node=-1;

    bool init() {
        if(!glfwInit()) return false;
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
        glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
        window=glfwCreateWindow(1024,768,"OBJ Viewer (NeHe 1-5 Style)",0,0);
        if(!window) return false;
        glfwMakeContextCurrent(window);
        glewExperimental=GL_TRUE;
        if(glewInit()!=GLEW_OK) return false;
        glfwGetFramebufferSize(window,&fbW,&fbH);
        glfwSetWindowUserPointer(window,this);
        glfwSetFramebufferSizeCallback(window,[](GLFWwindow*w,int fw,int fh){
            ((App*)glfwGetWindowUserPointer(w))->fbW=fw;((App*)glfwGetWindowUserPointer(w))->fbH=fh;
        });
        glfwSetKeyCallback(window,[](GLFWwindow*w,int key,int sc,int act,int mods){
            ((App*)glfwGetWindowUserPointer(w))->on_key(key,act,mods);
        });
        glfwSetCursorPosCallback(window,[](GLFWwindow*w,double mx,double my){
            ((App*)glfwGetWindowUserPointer(w))->on_mouse(mx,my);
        });

        glEnable(GL_DEPTH_TEST);
        glEnable(GL_CULL_FACE);

        // Flat shader (non-skinned)
        const char* vs_flat =
            "#version 330 core\n"
            "layout(location=0)in vec3 aP;"
            "layout(location=1)in vec3 aN;"
            "layout(location=2)in vec3 aC;"
            "layout(location=3)in vec2 aU;"
            "uniform mat4 uMVP,uM;"
            "out vec3 vN,vC,vP;"
            "void main(){"
            "vec4 wp=uM*vec4(aP,1);vP=wp.xyz;"
            "vN=mat3(transpose(inverse(uM)))*aN;"
            "vC=aC;gl_Position=uMVP*vec4(aP,1);"
            "}";
        const char* fs_flat =
            "#version 330 core\n"
            "in vec3 vN,vC,vP;"
            "uniform vec3 uVP,uLD;"
            "uniform float uAmb;"
            "uniform vec3 uCol;"
            "out vec4 F;"
            "void main(){"
            "vec3 col=vC*uCol;"
            "vec3 n=normalize(vN);"
            "vec3 ld=normalize(-uLD);"
            "float df=max(dot(n,ld),0);"
            "vec3 vd=normalize(uVP-vP);"
            "vec3 rd=reflect(ld,n);"
            "float sp=pow(max(dot(vd,rd),0),64);"
            "float sh=step(0.001,df);"
            "vec3 amb=uAmb*col;"
            "vec3 dif=df*col;"
            "vec3 spe=sh*sp*vec3(0.9,0.92,0.95);"
            "F=vec4(min(amb+dif+spe,vec3(1)),1);"
            "}";
        flat_shader=make_shader(vs_flat,fs_flat);

        // Skin shader (with bone uniforms)
        const char* vs_skin =
            "#version 330 core\n"
            "layout(location=0)in vec3 aP;"
            "layout(location=1)in vec3 aN;"
            "layout(location=2)in vec3 aC;"
            "layout(location=3)in vec2 aU;"
            "layout(location=4)in vec4 aJ;"
            "layout(location=5)in vec4 aW;"
            "uniform mat4 uMVP,uM;"
            "uniform vec4 uBones[320];"
            "out vec3 vN,vC,vP;"
            "void main(){"
            "mat4 bm=mat4(0);"
            "for(int i=0;i<4;i++){"
            "int bi=int(aJ[i]);float w=aW[i];"
            "for(int r=0;r<4;r++){int ci=bi*4+r;if(ci<320)bm[r]+=w*uBones[ci];}"
            "}"
            "vec4 wp=uM*bm*vec4(aP,1);vP=wp.xyz;"
            "vN=mat3(transpose(inverse(uM*bm)))*aN;"
            "vC=aC;gl_Position=uMVP*bm*vec4(aP,1);"
            "}";
        const char* fs_skin =
            "#version 330 core\n"
            "in vec3 vN,vC,vP;"
            "uniform vec3 uVP,uLD;"
            "uniform float uAmb;"
            "uniform vec3 uCol;"
            "out vec4 F;"
            "void main(){"
            "vec3 col=vC*uCol;"
            "vec3 n=normalize(vN);"
            "vec3 ld=normalize(-uLD);"
            "float df=max(dot(n,ld),0);"
            "vec3 vd=normalize(uVP-vP);"
            "vec3 rd=reflect(ld,n);"
            "float sp=pow(max(dot(vd,rd),0),64);"
            "float sh=step(0.001,df);"
            "vec3 amb=uAmb*col;"
            "vec3 dif=df*col;"
            "vec3 spe=sh*sp*vec3(0.9,0.92,0.95);"
            "F=vec4(min(amb+dif+spe,vec3(1)),1);"
            "}";
        skin_shader=make_shader(vs_skin,fs_skin);

        // Build test meshes
        build_test_scene();

        glfwSetInputMode(window,GLFW_CURSOR,GLFW_CURSOR_DISABLED);
        return true;
    }

    void build_test_scene() {
        // === CUBE (for NeHe 1-5 style) ===
        float cs=0.5f;
        vec3 cube_colors[6]={{1,0,0},{0,1,0},{0,0,1},{1,1,0},{1,0,1},{0,1,1}};
        // Front (z=cs)
        auto add_face=[&](vec3 a,vec3 b,vec3 c,vec3 d,vec3 n,vec3 col){
            int base=(int)cube_mesh.submeshes[0].verts.size()/11;
            auto p=[&](vec3 v){cube_mesh.submeshes[0].verts.push_back(v.x);cube_mesh.submeshes[0].verts.push_back(v.y);cube_mesh.submeshes[0].verts.push_back(v.z);cube_mesh.submeshes[0].verts.push_back(n.x);cube_mesh.submeshes[0].verts.push_back(n.y);cube_mesh.submeshes[0].verts.push_back(n.z);cube_mesh.submeshes[0].verts.push_back(col.x);cube_mesh.submeshes[0].verts.push_back(col.y);cube_mesh.submeshes[0].verts.push_back(col.z);cube_mesh.submeshes[0].verts.push_back(0);cube_mesh.submeshes[0].verts.push_back(0);};
            p(a);p(b);p(c);p(a);p(c);p(d);
            cube_mesh.submeshes[0].idx.push_back(base);cube_mesh.submeshes[0].idx.push_back(base+1);cube_mesh.submeshes[0].idx.push_back(base+2);
            cube_mesh.submeshes[0].idx.push_back(base+3);cube_mesh.submeshes[0].idx.push_back(base+4);cube_mesh.submeshes[0].idx.push_back(base+5);
        };
        cube_mesh.submeshes.resize(1);
        add_face({-cs,-cs,cs},{cs,-cs,cs},{cs,cs,cs},{-cs,cs,cs},{0,0,1},cube_colors[0]);
        add_face({cs,-cs,-cs},{-cs,-cs,-cs},{-cs,cs,-cs},{cs,cs,-cs},{0,0,-1},cube_colors[1]);
        add_face({-cs,-cs,-cs},{-cs,-cs,cs},{-cs,cs,cs},{-cs,cs,-cs},{-1,0,0},cube_colors[2]);
        add_face({cs,-cs,cs},{cs,-cs,-cs},{cs,cs,-cs},{cs,cs,cs},{1,0,0},cube_colors[3]);
        add_face({-cs,cs,cs},{cs,cs,cs},{cs,cs,-cs},{-cs,cs,-cs},{0,1,0},cube_colors[4]);
        add_face({-cs,-cs,-cs},{cs,-cs,-cs},{cs,-cs,cs},{-cs,-cs,cs},{0,-1,0},cube_colors[5]);
        cube_mesh.upload();

        // Add cube to scene
        int cube_node=scene.add_node("cube");
        scene.nodes[cube_node].mesh=&cube_mesh;
        scene.nodes[cube_node].pos={0,0.5f,0};
        scene.nodes[cube_node].scale={1.5f,1.5f,1.5f};

        // === SKINNED TEST CUBE (for skeleton demo) ===
        // Create skinned cube with 2 bones
        SubMesh sk_cube;
        float s2=0.4f;
        // Vertices: bottom half weighted to bone 0, top half to bone 1
        auto push_sk=[&](vec3 p,vec3 n,vec3 c,float j0,float j1,float w0,float w1){
            sk_cube.verts.push_back(p.x);sk_cube.verts.push_back(p.y);sk_cube.verts.push_back(p.z);
            sk_cube.verts.push_back(n.x);sk_cube.verts.push_back(n.y);sk_cube.verts.push_back(n.z);
            sk_cube.verts.push_back(c.x);sk_cube.verts.push_back(c.y);sk_cube.verts.push_back(c.z);
            sk_cube.verts.push_back(0);sk_cube.verts.push_back(0);
            sk_cube.verts.push_back(j0);sk_cube.verts.push_back(j1);sk_cube.verts.push_back(0);sk_cube.verts.push_back(0);
            sk_cube.verts.push_back(w0);sk_cube.verts.push_back(w1);sk_cube.verts.push_back(0);sk_cube.verts.push_back(0);
        };
        auto add_sk_face=[&](vec3 a,vec3 b,vec3 c,vec3 d,vec3 n,vec3 col,float j0,float j1,float w0,float w1){
            int base=(int)sk_cube.verts.size()/20;
            push_sk(a,n,col,j0,j1,w0,w1);push_sk(b,n,col,j0,j1,w0,w1);push_sk(c,n,col,j0,j1,w0,w1);
            push_sk(a,n,col,j0,j1,w0,w1);push_sk(c,n,col,j0,j1,w0,w1);push_sk(d,n,col,j0,j1,w0,w1);
            sk_cube.idx.push_back(base);sk_cube.idx.push_back(base+1);sk_cube.idx.push_back(base+2);
            sk_cube.idx.push_back(base+3);sk_cube.idx.push_back(base+4);sk_cube.idx.push_back(base+5);
        };
        // Top half (y > 0): bone 1
        // Bottom half (y < 0): bone 0
        // Front face
        add_sk_face({-s2,-s2,s2},{s2,-s2,s2},{s2,s2,s2},{-s2,s2,s2},{0,0,1},{1,0.5f,0.5f}, 0,1, 0.5f,0.5f);
        add_sk_face({s2,-s2,-s2},{-s2,-s2,-s2},{-s2,s2,-s2},{s2,s2,-s2},{0,0,-1},{0.5f,1,0.5f}, 0,1, 0.5f,0.5f);
        add_sk_face({-s2,-s2,-s2},{-s2,-s2,s2},{-s2,s2,s2},{-s2,s2,-s2},{-1,0,0},{0.5f,0.5f,1}, 0,1, 0.5f,0.5f);
        add_sk_face({s2,-s2,s2},{s2,-s2,-s2},{s2,s2,-s2},{s2,s2,s2},{1,0,0},{1,1,0.5f}, 0,1, 0.5f,0.5f);
        add_sk_face({-s2,s2,s2},{s2,s2,s2},{s2,s2,-s2},{-s2,s2,-s2},{0,1,0},{1,0.5f,1}, 0,1, 0.5f,0.5f);
        add_sk_face({-s2,-s2,-s2},{s2,-s2,-s2},{s2,-s2,s2},{-s2,-s2,s2},{0,-1,0},{0.5f,1,1}, 0,1, 0.5f,0.5f);
        sk_cube.skinned=true;

        this->skin_mesh.submeshes.push_back(sk_cube);
        this->skin_mesh.upload();

        // Create skeleton with 2 bones
        skeleton.add("bone0");
        skeleton.add("bone1",0);

        // Bind pose: bone0 at origin, bone1 at (0, 0.8, 0) relative to bone0
        // inv_bind = inverse of bind-pose world matrix
        skeleton.bones[0].inv_bind=mat4::id();
        skeleton.bones[1].inv_bind=mat4::trans({0,-0.8f,0});

        // Scene structure (mesh and skeleton are siblings under skinned_root):
        //   skinned_root (identity)
        //     ├── skin_mesh_node (identity, has the mesh)
        //     └── skeleton_root (identity)
        //           └── bone0 (animated)
        //                 └── bone1 (offset 0.8, animated)
        int sk_root=scene.add_node("skinned_root");
        int skin_mesh_node=scene.add_node("skin_mesh_node",sk_root);
        scene.nodes[skin_mesh_node].mesh=&this->skin_mesh;
        int skel_root=scene.add_node("skeleton_root",sk_root);
        int bone0_node=scene.add_node("bone0",skel_root);
        int bone1_node=scene.add_node("bone1",bone0_node);
        scene.nodes[bone1_node].pos={0,0.8f,0};

        Animation anim;
        anim.name="test_skin";
        anim.duration=4;

        // Bone 0: full rotation around Y
        AnimChannel ch0;
        ch0.node=bone0_node;
        ch0.rot_keys={{0,quat::from_axis(0,{0,1,0})},{2,quat::from_axis(3.14159f,{0,1,0})},{4,quat::from_axis(6.28318f,{0,1,0})}};
        anim.channels.push_back(ch0);

        // Bone 1: swing around X
        AnimChannel ch1;
        ch1.node=bone1_node;
        ch1.rot_keys={{0,quat::from_axis(0,{1,0,0})},{1,quat::from_axis(1.5f,{1,0,0})},{2,quat::from_axis(0,{1,0,0})},{3,quat::from_axis(-1.5f,{1,0,0})},{4,quat::from_axis(0,{1,0,0})}};
        anim.channels.push_back(ch1);

        animations.push_back(anim);
        current_anim=0;

        // Init skeleton from scene
        skeleton.bones[0].world=scene.nodes[bone0_node].local_mat();
        skeleton.bones[1].world=scene.nodes[bone1_node].local_mat();
        skeleton.compute_skin();

        scene.update();

        fprintf(stderr,"Test scene built: %d nodes, %d bones, %d animations\n",
            (int)scene.nodes.size(),(int)skeleton.bones.size(),(int)animations.size());
    }

    void on_key(int key, int, int mods) {
        if(key==GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window,1);
        if(key==GLFW_KEY_SPACE) { playing=!playing; }
        if(key==GLFW_KEY_R) { anim_time=0; }
        if(key==GLFW_KEY_F1) {
            mouse_captured=!mouse_captured;
            glfwSetInputMode(window,GLFW_CURSOR,mouse_captured?GLFW_CURSOR_DISABLED:GLFW_CURSOR_NORMAL);
        }
        // Load OBJ files with 1-5 keys
        if(key>=GLFW_KEY_1 && key<=GLFW_KEY_5) {
            const char* names[]={"","teapot.obj","cube.obj","",""};
            int idx=key-GLFW_KEY_1;
            if(idx==0) { // 1: load teapot
                Mesh m;
                if(load_obj("teapot.obj",m)) {
                    m.upload();
                    scene.meshes.push_back(m);
                    int n=scene.add_node("loaded_obj",scene.root);
                    scene.nodes[n].mesh=&scene.meshes.back();
                    scene.nodes[n].pos={0,0,0};
                    scene.nodes[n].scale={0.1f,0.1f,0.1f};
                    fprintf(stderr,"Loaded teapot.obj\n");
                }
            } else if(idx==1) {
                Mesh m;
                if(load_obj("cube.obj",m)) {
                    m.upload();
                    scene.meshes.push_back(m);
                    int n=scene.add_node("loaded_cube",scene.root);
                    scene.nodes[n].mesh=&scene.meshes.back();
                    scene.nodes[n].pos={2,0,0};
                    fprintf(stderr,"Loaded cube.obj\n");
                }
            }
        }
    }

    void on_mouse(double x, double y) {
        if(!mouse_captured) return;
        if(last_mx==0&&last_my==0){last_mx=x;last_my=y;return;}
        float dx=(float)(x-last_mx)*0.003f;
        float dy=(float)(y-last_my)*0.003f;
        cam_yaw+=dx; cam_pitch+=dy;
        if(cam_pitch>1.5f) cam_pitch=1.5f;
        if(cam_pitch<-1.5f) cam_pitch=-1.5f;
        last_mx=x;last_my=y;
    }

    void update(float dt) {
        // Camera
        cam_eye.x=cam_center.x+sinf(cam_yaw)*cosf(cam_pitch)*5;
        cam_eye.y=cam_center.y+sinf(cam_pitch)*5;
        cam_eye.z=cam_center.z+cosf(cam_yaw)*cosf(cam_pitch)*5;

        // Animation
        if(playing && !animations.empty()) {
            anim_time+=dt;
            if(animations[current_anim].duration>0)
                anim_time=fmodf(anim_time,animations[current_anim].duration);
        }
        if(!animations.empty())
            animations[current_anim].eval(anim_time,scene);

        // Update skeleton from scene nodes
        if(!skeleton.bones.empty()) {
            int bone0_node=scene.find("bone0");
            int bone1_node=scene.find("bone1");
            if(bone0_node>=0) skeleton.bones[0].world=scene.nodes[bone0_node].local_mat();
            if(bone1_node>=0) skeleton.bones[1].world=scene.nodes[bone1_node].local_mat();
            skeleton.compute_skin();
        }

        scene.update();
    }

    void render() {
        // Matrices
        float ar=(float)fbW/(float)fbH;
        mat4 proj=mat4::persp(0.6f,ar,0.1f,100);
        mat4 view=mat4::lookat(cam_eye,cam_center,{0,1,0});

        glViewport(0,0,fbW,fbH);
        glClearColor(0.2f,0.2f,0.3f,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);

        // Draw grid
        draw_grid(proj,view);

        // Draw all scene nodes
        for(auto& node : scene.nodes) {
            if(!node.mesh) continue;
            mat4 m=node.world;
            bool skinned=false;
            for(auto& sm : node.mesh->submeshes)
                if(sm.skinned){skinned=true;break;}

            GLuint prog=skinned?skin_shader:flat_shader;
            mat4 mvp=proj*view*m;
            glUseProgram(prog);
            glUniformMatrix4fv(glGetUniformLocation(prog,"uMVP"),1,GL_FALSE,mvp.m);
            glUniformMatrix4fv(glGetUniformLocation(prog,"uM"),1,GL_FALSE,m.m);
            glUniform3fv(glGetUniformLocation(prog,"uVP"),1,&cam_eye.x);
            vec3 ldir={0.5f,1,0.3f};
            glUniform3fv(glGetUniformLocation(prog,"uLD"),1,&ldir.x);
            glUniform1f(glGetUniformLocation(prog,"uAmb"),0.2f);
            glUniform3f(glGetUniformLocation(prog,"uCol"),1,1,1);

            if(skinned) {
                float uniforms[80*16];
                for(int i=0;i<(int)skeleton.bones.size();i++) {
                    for(int c=0;c<4;c++) {
                        uniforms[i*16+c*4+0]=skeleton.bones[i].skin.m[c*4+0];
                        uniforms[i*16+c*4+1]=skeleton.bones[i].skin.m[c*4+1];
                        uniforms[i*16+c*4+2]=skeleton.bones[i].skin.m[c*4+2];
                        uniforms[i*16+c*4+3]=skeleton.bones[i].skin.m[c*4+3];
                    }
                }
                glUniform4fv(glGetUniformLocation(prog,"uBones"),320,uniforms);
            }
            node.mesh->draw(prog);
        }

        // HUD
        glDisable(GL_DEPTH_TEST);
        GLuint ui_sh=flat_shader;
        glUseProgram(ui_sh);
        // Simple ortho projection for text (we skip text rendering for now)
        glEnable(GL_DEPTH_TEST);

        glfwSwapBuffers(window);
    }

    void draw_grid(mat4 proj, mat4 view) {
        // Simple grid with lines shader
        static const char* vs_grid =
            "#version 330 core\nlayout(location=0)in vec3 aP;uniform mat4 uMVP;void main(){gl_Position=uMVP*vec4(aP,1);}";
        static const char* fs_grid =
            "#version 330 core\nuniform vec3 uC;out vec4 F;void main(){F=vec4(uC,1);}";
        static GLuint gprog=0;
        if(!gprog) gprog=make_shader(vs_grid,fs_grid);
        glUseProgram(gprog);

        std::vector<float> grid_v;
        for(int i=-10;i<=10;i++) {
            grid_v.push_back((float)i);grid_v.push_back(0);grid_v.push_back(-10.0f);
            grid_v.push_back((float)i);grid_v.push_back(0);grid_v.push_back(10.0f);
            grid_v.push_back(-10.0f);grid_v.push_back(0);grid_v.push_back((float)i);
            grid_v.push_back(10.0f);grid_v.push_back(0);grid_v.push_back((float)i);
        }
        GLuint vao,vbo;
        glGenVertexArrays(1,&vao);
        glGenBuffers(1,&vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,grid_v.size()*4,grid_v.data(),GL_STREAM_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,12,0); glEnableVertexAttribArray(0);

        mat4 mvp=proj*view*mat4::id();
        glUniformMatrix4fv(glGetUniformLocation(gprog,"uMVP"),1,GL_FALSE,mvp.m);
        glUniform3f(glGetUniformLocation(gprog,"uC"),0.4f,0.4f,0.5f);
        glDrawArrays(GL_LINES,0,(GLsizei)grid_v.size()/3);
        glDeleteBuffers(1,&vbo);
        glDeleteVertexArrays(1,&vao);
    }

    void run() {
        double last=glfwGetTime();
        while(!glfwWindowShouldClose(window)) {
            double now=glfwGetTime();
            float dt=(float)(now-last); last=now;
            if(dt>0.05f) dt=0.05f;

            update(dt);
            render();
            glfwPollEvents();
        }
    }
};

// ======================== SELF TEST ========================
bool run_self_test() {
    bool ok = true;
    auto check = [&ok](bool cond, const char* msg) {
        if(!cond) { fprintf(stderr,"  FAIL: %s\n",msg); ok=false; }
        else fprintf(stderr,"  OK:   %s\n",msg);
    };

    fprintf(stderr,"\n=== SELF TEST ===\n");

    // 1. mat4 multiplication order: I * A == A, A * I == A
    mat4 I = mat4::id();
    mat4 A = mat4::trans({1,2,3});
    mat4 IA = I * A;  // I * A = A (I applied first, then A? No, column vectors: I then A)
    mat4 AI = A * I;  // A * I = A (I then A)
    check(IA.m[12]==1&&IA.m[13]==2&&IA.m[14]==3, "I * T == T");
    check(AI.m[12]==1&&AI.m[13]==2&&AI.m[14]==3, "T * I == T");

    // 2. Parent * local = world (column vectors: local first, then parent)
    mat4 parent = mat4::trans({10,0,0});
    mat4 local  = mat4::trans({0,5,0});
    mat4 world  = parent * local;  // local first (to (0,5,0)), then parent (to (10,5,0))
    check(world.m[12]==10&&world.m[13]==5, "parent*local: vertex at (0,0) -> parent*(local*v) = (10,5)");

    // Wrong order would give: local * parent = translate(0,5,0) * translate(10,0,0) = translate(10,5,0)
    // Same result for pure translations! Need rotation to distinguish.
    mat4 R = mat4::rot_y(1.5708f); // 90 degrees around Y: (1,0,0) -> (0,0,-1)
    world = parent * R; // R first, then parent
    vec3 v = world.xform({1,0,0}); // R*(1,0,0) = (0,0,-1), then parent*(0,0,-1) = (10,0,-1)
    check(fabsf(v.x-10)<0.01f && fabsf(v.z+1)<0.01f, "parent*R: R then parent = (10,0,-1)");

    // 3. Quaternion to matrix
    quat q = quat::from_axis(1.5708f, {0,1,0}); // 90 deg around Y
    vec3 r = q.rotate({1,0,0}); // should be (0,0,-1)
    check(fabsf(r.x)<0.01f && fabsf(r.z+1)<0.01f, "quat rotate (1,0,0) by 90Y -> (0,0,-1)");

    // 4. Quaternion slerp identity
    quat qid;
    quat qs = quat::slerp(qid, qid, 0.5f);
    check(fabsf(qs.w-1)<0.01f, "quat slerp identity");

    // 5. Scene graph with multiple roots
    {
        Scene sc;
        int r1 = sc.add_node("root1");
        int c1 = sc.add_node("child1", r1);
        sc.nodes[c1].pos = {5,0,0};
        int r2 = sc.add_node("root2");
        sc.nodes[r2].pos = {20,0,0};
        sc.update();
        check(sc.nodes[r1].world.m[12]==0, "root1 at origin");
        check(sc.nodes[c1].world.m[12]==5, "child1 at parent*local = (5,0,0)");
        check(sc.nodes[r2].world.m[12]==20, "root2 at (20,0,0)");
    }

    // 6. Animation eval
    {
        Animation anim;
        anim.duration = 2;
        anim.loop = false;
        Scene sc;
        int n = sc.add_node("test");
        AnimChannel ch;
        ch.node = n;
        ch.trans_keys = {{0,{0,0,0}}, {1,{10,0,0}}, {2,{20,0,0}}};
        anim.channels.push_back(ch);
        anim.eval(0.5f, sc);
        check(fabsf(sc.nodes[n].pos.x-5)<0.01f, "anim pos at t=0.5: x=5");
        anim.eval(2.0f, sc);
        check(fabsf(sc.nodes[n].pos.x-20)<0.01f, "anim pos at t=2: x=20");
    }

    // 7. Skeleton compute_skin (2 bones, parent-child)
    {
        Skeleton sk;
        sk.add("root");
        sk.add("child", 0);
        sk.bones[0].inv_bind = mat4::id();
        sk.bones[1].inv_bind = mat4::trans({0,-1,0}); // inv of bind pose (child at y=1)
        sk.bones[0].world = mat4::id();               // root at origin
        sk.bones[1].world = mat4::trans({0,1,0});     // child at y=1
        sk.compute_skin();

        // After compute_skin: bone1.world *= bone0.world = T(0,1,0) * I = T(0,1,0)
        // skin[1] = bone1.world * inv_bind[1] = T(0,1,0) * T(0,-1,0) = I
        check(fabsf(sk.bones[1].world.m[13]-1)<0.01f, "skeleton child world y=1");
        check(fabsf(sk.bones[1].skin.m[13])<0.01f, "skeleton child skin y=0 (bind pose)");
    }

    // 8. OBJ loader
    {
        Mesh m;
        if(load_obj("cube.obj", m)) {
            check(!m.submeshes.empty(), "OBJ loaded submeshes");
            if(!m.submeshes.empty()) {
                bool has_tris = !m.submeshes[0].idx.empty() && m.submeshes[0].idx.size()%3==0;
                check(has_tris, "OBJ has triangles (idx%3==0)");
                check(m.submeshes[0].verts.size()>=33, "OBJ has >= 33 verts floats (3 verts * 11 floats)");
            }
        } else {
            fprintf(stderr,"  SKIP: OBJ test (cube.obj not found)\n");
        }
    }

    // 9. mat4::rot_axis
    {
        mat4 R = mat4::rot_axis(3.14159f, {1,0,0}); // 180 deg around X
        vec3 v = R.xform({0,1,0});
        check(fabsf(v.y+1)<0.01f && fabsf(v.z)<0.01f, "rot_axis 180X: (0,1,0) -> (0,-1,0)");
    }

    fprintf(stderr,"=== %s ===\n\n", ok ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return ok;
}

// ======================== MAIN ========================
int main() {
    run_self_test();

    App app;
    if(!app.init()) {
        fprintf(stderr,"Failed to initialize\n");
        return 1;
    }
    app.run();
    return 0;
}
