#pragma once
#include <glad/gl.h>
#include "scene3d.hpp"
#include "atmosphere_shader.hpp"
#include "sky_shader.hpp"
#include <cstddef>
#include <iostream>

namespace apex3d::three {
inline constexpr char litVertex[] = R"(
#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 vertexColor;
layout(location=3) in vec2 surfaceData; // Surface id, offset from the cars' lane
uniform mat4 viewProjection;
uniform mat4 lightMatrix;
out vec3 worldPosition;
out vec3 worldNormal;
out vec3 color;
out vec4 lightPosition;
out float lift;
flat out float surface;
out float across;
// Terrain height under a world point: the same clamped bilinear lookup as
// Terrain::height in terrain.hpp, so CPU cameras and GPU geometry agree.
uniform sampler2D terrainMap;
uniform vec3 terrainFrame; // min x, min z, 1/cell
float terrainHeight(vec2 p){
    ivec2 size=textureSize(terrainMap,0);
    vec2 u=clamp((p-terrainFrame.xy)*terrainFrame.z,vec2(0.0),vec2(size-1));
    ivec2 i=min(ivec2(u),size-2);vec2 f=u-vec2(i);
    float a=texelFetch(terrainMap,i,0).r,b=texelFetch(terrainMap,i+ivec2(1,0),0).r;
    float c=texelFetch(terrainMap,i+ivec2(0,1),0).r,d=texelFetch(terrainMap,i+ivec2(1,1),0).r;
    return mix(mix(a,b,f.x),mix(c,d,f.x),f.y);
}
void main(){
    vec3 p=position+vec3(0.0,terrainHeight(position.xz),0.0);
    // Raising by h(x,z) is a shear, so normals take its inverse transpose:
    // n' = (nx - ny*dh/dx, ny, nz - ny*dh/dz). Slopes then catch the sun.
    float e=1.0/terrainFrame.z;
    vec2 slope=vec2(terrainHeight(position.xz+vec2(e,0.0))-terrainHeight(position.xz-vec2(e,0.0)),
                    terrainHeight(position.xz+vec2(0.0,e))-terrainHeight(position.xz-vec2(0.0,e)))/(2.0*e);
    worldPosition=p;worldNormal=vec3(normal.x-normal.y*slope.x,normal.y,normal.z-normal.y*slope.y);color=vertexColor;
    // Mesh heights are relative to the terrain, so this is height above the ground.
    lift=position.y;
    surface=surfaceData.x;across=surfaceData.y;
    lightPosition=lightMatrix*vec4(p,1.0);
    gl_Position=viewProjection*vec4(p,1.0);
})";
// Fragment bodies omit #version: program() adds it and atmosphereGlsl.
inline constexpr char litFragment[] = R"(
in vec3 worldPosition;
in vec3 worldNormal;
in vec3 color;
in vec4 lightPosition;
in float lift;
flat in float surface;
in float across;
uniform vec3 eyePosition;
uniform float groundLevel; // terrain height under the camera
uniform sampler2D shadowMap;
uniform bool shadowsEnabled;
uniform vec3 sunDirection;
uniform vec3 sunTint;
out vec4 fragmentColor;
float shade(vec3 n,vec3 sun){
    if(!shadowsEnabled)return 0.0;
    vec3 p=lightPosition.xyz/lightPosition.w*0.5+0.5;
    if(p.z>1.0||p.z<0.0||p.x<0.0||p.x>1.0||p.y<0.0||p.y>1.0)return 0.0;
    float bias=max(0.00025*(1.0-dot(n,sun)),0.00010);
    vec2 texel=1.0/vec2(textureSize(shadowMap,0));
    float blocked=0.0;
    for(int x=-1;x<=1;++x)for(int y=-1;y<=1;++y)
        blocked += p.z-bias>texture(shadowMap,p.xy+vec2(x,y)*texel).r?1.0:0.0;
    return blocked/9.0;
}
// Detail on a feature of `size` metres fades out once one pixel covers about
// half of it, so it never shimmers. `footprint` is metres per pixel.
float keep(float size,float footprint){return 1.0-smoothstep(size*0.2,size*0.6,footprint);}
float fbm(vec2 p){return noise(p)*0.5+noise(p*2.03+7.1)*0.3+noise(p*4.01+3.7)*0.2;}
// Procedural asphalt and grass, in linear light. Every term averages to the
// plain colour, so far away (where the detail fades) the surfaces match the
// sky pass's analytic ground and the earlier look.
vec3 surfaceAlbedo(vec3 base,vec2 p,vec3 view,float distance){
    float footprint=max(length(fwidth(p)),0.0001);
    if(surface>0.5&&surface<1.5){
        // Aggregate grain (~10 cm) and patches of wear and repair (~3 m).
        float grain=(noise(p*10.0)-0.5)*0.24*keep(0.1,footprint);
        float wear=(fbm(p*0.33)-0.5)*0.22*keep(3.0,footprint);
        // Rubber laid down by the cars: two tyre tracks 0.8 m either side of
        // the lane the cars drive in, on a broader darkened band, patchier
        // along the lap.
        float a=abs(across);
        float rubber=exp(-pow((a-0.8)/0.35,2.0))*0.55+exp(-pow(across/1.7,2.0))*0.45;
        rubber*=0.75+0.5*noise(p*0.12);
        // Weathered asphalt is a mid grey (albedo about 0.1), lighter than the
        // fresh blue-black vertex colour, which leaves room for the rubber.
        vec3 weathered=vec3(0.072,0.071,0.075)*(1.0+grain+wear);
        return mix(weathered,vec3(0.012,0.012,0.013),clamp(rubber*0.65*keep(0.6,footprint),0.0,1.0));
    }
    if(surface>1.5){
        // Lush and drier patches (~50 m), shifting hue rather than brightness.
        float far=1.0-smoothstep(1500.0,4000.0,distance);
        float dry=(fbm(p*0.02)-0.5)*2.0*far;
        vec3 tint=mix(vec3(1.0),dry>0.0?vec3(1.30,1.06,0.70):vec3(0.86,1.04,0.92),abs(dry));
        // Clumps (~4 m) and blades (~30 cm).
        float clumps=(fbm(p*0.25)-0.5)*0.20*keep(4.0,footprint);
        float blades=(noise(p*3.3)-0.5)*0.16*keep(0.3,footprint);
        // Mowing stripes 6 m wide: blades laid one way look lighter from one
        // side and darker from the other, so the sign follows the view.
        float stripe=smoothstep(-0.25,0.25,sin(p.y*3.14159/6.0));
        float facing=dot(normalize(view.xz+vec2(0.0001)),vec2(0.0,1.0));
        float mowing=(stripe-0.5)*0.10*facing*keep(6.0,footprint)*(1.0-smoothstep(300.0,700.0,distance));
        return base*tint*(1.0+clumps+blades+mowing);
    }
    return base;
}
void main(){
    vec3 n=normalize(worldNormal),sun=sunDirection;
    float diffuse=max(dot(n,sun),0.0),shadow=shade(n,sun);
    vec3 toEye=eyePosition-worldPosition;float distance=length(toEye);
    vec3 view=toEye/max(distance,0.0001);
    float spec=pow(max(dot(n,normalize(sun+view)),0.0),48.0)*0.16;
    vec3 linearColor=surfaceAlbedo(pow(color,vec3(2.2)),worldPosition.xz,view,distance);
    // Walls see less open sky close to the ground (barrier feet, tyre sides,
    // trunks), so their ambient fades over the first 1.2 m. Up- and
    // down-facing surfaces keep their full hemisphere term.
    float occlusion=mix(1.0,mix(0.55,1.0,smoothstep(0.0,1.2,lift)),1.0-abs(n.y));
    // Direct sun (diffuse and highlight) carries the late-race tint; ambient sky light doesn't.
    vec3 lit=linearColor*(hemisphereAmbient(n)*occlusion+(1.0-shadow*0.82)*diffuse*0.85*sunTint)+sunTint*(spec*(1.0-shadow)*0.32);
    // Red gantry lamps remain legible in shadow without an engine/bloom effect.
    if(color.r>0.98&&color.g<0.04)lit=max(lit,linearColor*0.8);
    vec3 hazed=mix(lit,hazeColour(-view,sun,sunTint),hazeAmount(distance,eyePosition.y-groundLevel,worldPosition.y-groundLevel));
    fragmentColor=vec4(toneMap(hazed),1.0);
})";
inline constexpr char depthVertex[] = R"(
#version 330 core
layout(location=0) in vec3 position;
uniform mat4 lightMatrix;
// Terrain height under a world point: the same clamped bilinear lookup as
// Terrain::height in terrain.hpp, so CPU cameras and GPU geometry agree.
uniform sampler2D terrainMap;
uniform vec3 terrainFrame; // min x, min z, 1/cell
float terrainHeight(vec2 p){
    ivec2 size=textureSize(terrainMap,0);
    vec2 u=clamp((p-terrainFrame.xy)*terrainFrame.z,vec2(0.0),vec2(size-1));
    ivec2 i=min(ivec2(u),size-2);vec2 f=u-vec2(i);
    float a=texelFetch(terrainMap,i,0).r,b=texelFetch(terrainMap,i+ivec2(1,0),0).r;
    float c=texelFetch(terrainMap,i+ivec2(0,1),0).r,d=texelFetch(terrainMap,i+ivec2(1,1),0).r;
    return mix(mix(a,b,f.x),mix(c,d,f.x),f.y);
}
void main(){gl_Position=lightMatrix*vec4(position+vec3(0.0,terrainHeight(position.xz),0.0),1.0);}
)";
inline constexpr char depthFragment[] = R"(
#version 330 core
void main(){}
)";
// With `atmosphere`, the fragment source is a body without #version and is
// compiled as #version + atmosphereGlsl + body.
inline GLuint program(const char* vs,const char* fs,bool atmosphere=false) {
    const auto shader=[atmosphere](GLenum kind,const char* source){
        GLuint id=glCreateShader(kind);
        if(atmosphere&&kind==GL_FRAGMENT_SHADER){
            const char* parts[]{"#version 330 core\n",atmosphereGlsl,source};glShaderSource(id,3,parts,nullptr);
        } else glShaderSource(id,1,&source,nullptr);
        glCompileShader(id);
        GLint okay=GL_FALSE;glGetShaderiv(id,GL_COMPILE_STATUS,&okay);
        if(okay!=GL_TRUE){char log[2048]{};glGetShaderInfoLog(id,sizeof(log),nullptr,log);std::cerr<<"3D shader: "<<log<<'\n';glDeleteShader(id);return GLuint{0};}
        return id;
    };
    GLuint a=shader(GL_VERTEX_SHADER,vs),b=shader(GL_FRAGMENT_SHADER,fs);
    if(!a||!b){glDeleteShader(a);glDeleteShader(b);return 0;}
    GLuint id=glCreateProgram();glAttachShader(id,a);glAttachShader(id,b);glLinkProgram(id);glDeleteShader(a);glDeleteShader(b);
    GLint okay=GL_FALSE;glGetProgramiv(id,GL_LINK_STATUS,&okay);
    if(okay!=GL_TRUE){char log[2048]{};glGetProgramInfoLog(id,sizeof(log),nullptr,log);std::cerr<<"3D program: "<<log<<'\n';glDeleteProgram(id);return 0;}
    return id;
}
struct Buffer {
    GLuint vao{},vbo{};GLsizei count{};
    void create() {
        glGenVertexArrays(1,&vao);glGenBuffers(1,&vbo);glBindVertexArray(vao);glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);glEnableVertexAttribArray(0);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,nx)));glEnableVertexAttribArray(1);
        glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,r)));glEnableVertexAttribArray(2);
        glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,sizeof(Vertex),reinterpret_cast<void*>(offsetof(Vertex,surface)));glEnableVertexAttribArray(3);
        glBindVertexArray(0);
    }
    void update(const Mesh& mesh,GLenum usage=GL_DYNAMIC_DRAW) {
        count=static_cast<GLsizei>(mesh.size());glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,static_cast<GLsizeiptr>(mesh.size()*sizeof(Vertex)),mesh.data(),usage);
    }
    void draw(GLsizei first=0) const {glBindVertexArray(vao);glDrawArrays(GL_TRIANGLES,first,std::max(GLsizei{0},count-first));}
    void destroy(){glDeleteBuffers(1,&vbo);glDeleteVertexArrays(1,&vao);}
};
class Renderer {
public:
    bool initialize() {
        lit_=program(litVertex,litFragment,true);depth_=program(depthVertex,depthFragment);
        sky_=program(skyVertex,skyFragment,true);glGenVertexArrays(1,&skyVao_);
        if(!lit_||!depth_||!sky_)return false;
        // Terrain heights as a single-channel float texture, read with texelFetch.
        const auto& ground=terrain();
        glGenTextures(1,&terrainTexture_);glBindTexture(GL_TEXTURE_2D,terrainTexture_);
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);
        glTexImage2D(GL_TEXTURE_2D,0,GL_R32F,ground.columns,ground.rows,0,GL_RED,GL_FLOAT,ground.heights.data());
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        world_.create();heat_.create();car_.create();lights_.create();crew_.create();anchors_.create();
        glGenFramebuffers(1,&shadowFbo_);glGenTextures(1,&shadowTexture_);glBindTexture(GL_TEXTURE_2D,shadowTexture_);
        glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,shadowSize,shadowSize,0,GL_DEPTH_COMPONENT,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_BORDER);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_BORDER);
        const GLfloat border[]{1,1,1,1};glTexParameterfv(GL_TEXTURE_2D,GL_TEXTURE_BORDER_COLOR,border);
        glBindFramebuffer(GL_FRAMEBUFFER,shadowFbo_);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,shadowTexture_,0);
        glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);shadows_=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        if(!shadows_)std::cerr<<"Shadow buffer unavailable; directional lighting remains enabled.\n";

        return true;
    }
    void setWorld(const Mesh& mesh,const Mesh& anchors){world_.update(mesh,GL_STATIC_DRAW);anchors_.update(anchors,GL_STATIC_DRAW);}
    void setHeatmap(const Mesh& mesh){heat_.update(mesh,GL_STATIC_DRAW);}
    void update(const Mesh& car,const Mesh& lights,const Mesh& crew){car_.update(car);lights_.update(lights);crew_.update(crew);}
    // `sun` points towards the sun (sunDirection in sun_position.hpp).
    void draw(const CameraFrame& camera,int width,int height,int sceneWidth,bool points,V3 sun,V3 tint={1,1,1}) {
        glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);glDepthMask(GL_TRUE);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);
        const double extent=camera.shadowExtent;
        // Follow the car at metre precision; overview uses a whole-circuit map.
        const auto centre=camera.target;
        const auto& ground=terrain();
        const auto bindTerrain=[&](GLuint id){
            glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,terrainTexture_);glUniform1i(glGetUniformLocation(id,"terrainMap"),1);
            glUniform3f(glGetUniformLocation(id,"terrainFrame"),float(ground.minX),float(ground.minZ),float(1.0/ground.cell));
            glActiveTexture(GL_TEXTURE0);
        };
        lightMatrix_=orthographic(-extent,extent,-extent,extent,0.5,extent*5)*
            lookAt(centre+sun*(extent*2),centre);
        if(shadows_) {
            glBindFramebuffer(GL_FRAMEBUFFER,shadowFbo_);glViewport(0,0,shadowSize,shadowSize);glClear(GL_DEPTH_BUFFER_BIT);
            glUseProgram(depth_);glUniformMatrix4fv(glGetUniformLocation(depth_,"lightMatrix"),1,GL_FALSE,lightMatrix_.values.data());
            bindTerrain(depth_);
            glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.1F,2.0F);
            // The ground receives shadows but cannot cast one; skip it to avoid self-shadow precision artifacts.
            world_.draw(groundVertexCount());car_.draw();crew_.draw();glDisable(GL_POLYGON_OFFSET_FILL);
            glBindFramebuffer(GL_FRAMEBUFFER,0);
        }
        glViewport(0,0,width,height);glClearColor(0.025F,0.045F,0.055F,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glEnable(GL_SCISSOR_TEST);glScissor(0,0,sceneWidth,height);glClearColor(0.68F,0.76F,0.80F,1);glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);glViewport(0,0,sceneWidth,height);
        glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glUseProgram(sky_);glBindVertexArray(skyVao_);
        const auto forward=unit(camera.target-camera.eye),right=unit(cross(forward,{0,1,0})),up=cross(right,forward);
        glUniform3f(glGetUniformLocation(sky_,"forwardDirection"),float(forward.x),float(forward.y),float(forward.z));
        glUniform3f(glGetUniformLocation(sky_,"rightDirection"),float(right.x),float(right.y),float(right.z));
        glUniform3f(glGetUniformLocation(sky_,"upDirection"),float(up.x),float(up.y),float(up.z));
        glUniform1f(glGetUniformLocation(sky_,"aspectRatio"),float(sceneWidth)/height);
        glUniform1f(glGetUniformLocation(sky_,"tanHalfFov"),float(camera.tanHalfFov));
        // The sky pass draws the ground beyond the meshes analytically, so it needs height above the terrain.
        glUniform3f(glGetUniformLocation(sky_,"eyePosition"),float(camera.eye.x),float(camera.eye.y-ground.height(camera.eye.x,camera.eye.z)),float(camera.eye.z));
        glUniform3f(glGetUniformLocation(sky_,"sunDirection"),float(sun.x),float(sun.y),float(sun.z));
        glUniform3f(glGetUniformLocation(sky_,"sunTint"),float(tint.x),float(tint.y),float(tint.z));
        glDrawArrays(GL_TRIANGLES,0,3);glDepthMask(GL_TRUE);glEnable(GL_DEPTH_TEST);
        glUseProgram(lit_);glUniformMatrix4fv(glGetUniformLocation(lit_,"viewProjection"),1,GL_FALSE,camera.viewProjection.values.data());
        glUniformMatrix4fv(glGetUniformLocation(lit_,"lightMatrix"),1,GL_FALSE,lightMatrix_.values.data());
        glUniform3f(glGetUniformLocation(lit_,"eyePosition"),static_cast<float>(camera.eye.x),static_cast<float>(camera.eye.y),static_cast<float>(camera.eye.z));
        glUniform1f(glGetUniformLocation(lit_,"groundLevel"),float(ground.height(camera.eye.x,camera.eye.z)));
        glUniform1i(glGetUniformLocation(lit_,"shadowsEnabled"),shadows_?1:0);
        glUniform3f(glGetUniformLocation(lit_,"sunDirection"),float(sun.x),float(sun.y),float(sun.z));
        glUniform3f(glGetUniformLocation(lit_,"sunTint"),float(tint.x),float(tint.y),float(tint.z));
        bindTerrain(lit_);
        glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,shadowTexture_);glUniform1i(glGetUniformLocation(lit_,"shadowMap"),0);
        world_.draw();
        // Pull the flat overlay slightly towards the camera so the asphalt never shows through.
        // A stronger pull (slope -2, 8 depth steps) keeps the 5 mm overlay ahead of the
        // asphalt; the depth test stays LEQUAL so exact ties go to the overlay.
        glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-2.0F,-8.0F);heat_.draw();glDisable(GL_POLYGON_OFFSET_FILL);
        car_.draw();lights_.draw();crew_.draw();if(points)anchors_.draw();
        glDisable(GL_DEPTH_TEST);glViewport(0,0,width,height);
    }
    void destroy() {
        world_.destroy();heat_.destroy();car_.destroy();lights_.destroy();crew_.destroy();anchors_.destroy();
        glDeleteFramebuffers(1,&shadowFbo_);glDeleteTextures(1,&shadowTexture_);glDeleteTextures(1,&terrainTexture_);glDeleteProgram(lit_);glDeleteProgram(depth_);glDeleteProgram(sky_);glDeleteVertexArrays(1,&skyVao_);
    }
private:
    GLuint sky_{},skyVao_{};
    static constexpr int shadowSize=4096;
    GLuint lit_{},depth_{},shadowFbo_{},shadowTexture_{},terrainTexture_{};bool shadows_{};
    M4 lightMatrix_{};Buffer world_,heat_,car_,lights_,crew_,anchors_;
};
} // namespace apex3d::three
