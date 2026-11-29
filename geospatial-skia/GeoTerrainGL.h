// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
#pragma once

#include "AsyncGeoTerrain.h"

#include <GL/glew.h>
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <stdexcept>

namespace adecc::geo {

/** \brief Editable optical settings; never changes scientific input density. */
struct TerrainAppearance {
   float flElevation {1.0F};
   float flContourSpacing {0.12F};
   float flContourStrength {0.45F};
   float flLightAzimuth {0.9F};
   float flLightElevation {0.95F};
   float flAmbient {0.28F};
   float flFog {0.16F};
   float flExposure {1.1F};
   int iPalette {};
   bool bContours {true};
   bool bWireframe {};
   bool bGrid {true};
   bool bSamples {true};
   bool bGlow {true};
   bool bBloom {true};
};

/**
\brief Renders real address-density vertices with native managed Mesa GL 3.3.
\details A dedicated RGBA8/depth24 framebuffer holds the image while SDL/ImGui
   displays its completed texture. Height-field density, vertex normals and
   indexed topology come exclusively from the asynchronous numerical pipeline.
*/
class GeoTerrainGL final {
   GLuint uProgram {};
   GLuint uPostProgram {};
   GLuint uPostFramebuffer {},uPostTexture {},uPostVAO {};
   GLuint uVAO {},uVBO {},uIBO {};
   GLuint uPointVAO {},uPointVBO {};
   GLuint uGridVAO {},uGridVBO {};
   GLsizei iGridVertexCount {};
   GLuint uFramebuffer {},uTexture {},uDepth {};
   GLsizei iIndexCount {};
   GLsizei iSourcePointCount {};
   int iWidth {},iHeight {};

   /**
   \brief Links the embedded GLSL 3.30 shader.
   \param szVertex GLSL vertex shader.
   \param szFragment GLSL fragment shader.
   \returns Linked program.
   \throw std::runtime_error If shader compilation or linkage fails.
   */
   [[nodiscard]] static GLuint Program(char const* const szVertex,
      char const* const szFragment) {
      auto Stage=[](GLenum const eStage,char const* const szSource)->GLuint {
         GLuint const uShader=glCreateShader(eStage);
         glShaderSource(uShader,1,&szSource,nullptr);
         glCompileShader(uShader);
         GLint iOk {};
         glGetShaderiv(uShader,GL_COMPILE_STATUS,&iOk);
         if(!iOk) {
            std::array<char,4096> arrMessage {};
            glGetShaderInfoLog(uShader,static_cast<GLsizei>(arrMessage.size()),
               nullptr,arrMessage.data());
            glDeleteShader(uShader);
            throw std::runtime_error {
               std::format("GeoSpatial GLSL compile: {}",arrMessage.data())};
         }
         return uShader;
      };
      GLuint const uVS=Stage(GL_VERTEX_SHADER,szVertex);
      GLuint uFS {};
      try { uFS=Stage(GL_FRAGMENT_SHADER,szFragment); }
      catch(...) { glDeleteShader(uVS);throw; }
      GLuint const uResult=glCreateProgram();
      glAttachShader(uResult,uVS);
      glAttachShader(uResult,uFS);
      glLinkProgram(uResult);
      glDeleteShader(uVS);
      glDeleteShader(uFS);
      GLint iOk {};
      glGetProgramiv(uResult,GL_LINK_STATUS,&iOk);
      if(!iOk) {
         std::array<char,4096> arrMessage {};
         glGetProgramInfoLog(uResult,
            static_cast<GLsizei>(arrMessage.size()),nullptr,arrMessage.data());
         glDeleteProgram(uResult);
         throw std::runtime_error {
            std::format("GeoSpatial GLSL link: {}",arrMessage.data())};
      }
      return uResult;
   }

   /** \brief Recreates a complete framebuffer when real output size changes. */
   void EnsureSize(int const iNewWidth,int const iNewHeight) {
      int const iW=std::clamp(iNewWidth,1,4096);
      int const iH=std::clamp(iNewHeight,1,4096);
      if(iW==iWidth && iH==iHeight)
         return;
      if(uDepth)glDeleteRenderbuffers(1,&uDepth);
      if(uTexture)glDeleteTextures(1,&uTexture);
      if(uFramebuffer)glDeleteFramebuffers(1,&uFramebuffer);
      if(uPostTexture)glDeleteTextures(1,&uPostTexture);
      if(uPostFramebuffer)glDeleteFramebuffers(1,&uPostFramebuffer);
      uDepth=uTexture=uFramebuffer=uPostTexture=uPostFramebuffer=0;
      iWidth=iW;iHeight=iH;
      glGenFramebuffers(1,&uFramebuffer);
      glGenTextures(1,&uTexture);
      glGenRenderbuffers(1,&uDepth);
      glBindTexture(GL_TEXTURE_2D,uTexture);
      glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,iWidth,iHeight,0,
         GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
      glBindRenderbuffer(GL_RENDERBUFFER,uDepth);
      glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,
         iWidth,iHeight);
      glBindFramebuffer(GL_FRAMEBUFFER,uFramebuffer);
      glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,
         GL_TEXTURE_2D,uTexture,0);
      glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,
         GL_RENDERBUFFER,uDepth);
      if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
         throw std::runtime_error {"GeoSpatial OpenGL framebuffer incomplete"};
      glGenFramebuffers(1,&uPostFramebuffer);
      glGenTextures(1,&uPostTexture);
      glBindTexture(GL_TEXTURE_2D,uPostTexture);
      glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,iWidth,iHeight,0,
         GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
      glBindFramebuffer(GL_FRAMEBUFFER,uPostFramebuffer);
      glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,
         GL_TEXTURE_2D,uPostTexture,0);
      if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
         throw std::runtime_error {"GeoSpatial postprocess framebuffer incomplete"};
      glBindFramebuffer(GL_FRAMEBUFFER,0);
   }

public:
   /** \brief Builds native GLSL shader and vertex/indexed mesh buffers. */
   GeoTerrainGL() {
      constexpr char const* szVertex=R"GLSL(#version 330 core
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in float aDensity;
uniform float uYaw;
uniform float uPitch;
uniform float uDistance;
uniform float uAspect;
uniform float uElevation;
uniform vec2 uPan;
uniform int uSamplePass;
out vec3 vNormal;
out float vDensity;
out float vDepth;
out vec2 vGrid;
void main() {
   float cy=cos(uYaw),sy=sin(uYaw),cp=cos(uPitch),sp=sin(uPitch);
   vec3 p=aPosition;
   p.z*=uElevation;
   vec3 n=normalize(vec3(aNormal.xy,aNormal.z/uElevation));
   mat3 spin=mat3(cy,sy,0.0,-sy,cy,0.0,0.0,0.0,1.0);
   // GLSL matrices are column-major: positive world Z must rise on screen.
   mat3 tilt=mat3(1.0,0.0,0.0,0.0,cp,-sp,0.0,sp,cp);
   vGrid=p.xy;
   // Source samples and grid vertices have independent world-space heights.
   p=tilt*spin*p;
   n=tilt*spin*n;
   float z=max(1.0,uDistance-p.z);
   vec2 projected=vec2((p.x+uPan.x)/uAspect,p.y+uPan.y);
   float nearPlane=0.1,farPlane=250.0;
   float clipZ=((farPlane+nearPlane)/(farPlane-nearPlane))*z-
      (2.0*farPlane*nearPlane)/(farPlane-nearPlane);
   gl_Position=vec4(projected*1.65,clipZ,z);
   vNormal=normalize(n);
   vDensity=aDensity;
   vDepth=z;
   gl_PointSize=uSamplePass!=0?2.0+3.5*clamp(aDensity,0.0,1.0):1.0;
}
)GLSL";
      constexpr char const* szFragment=R"GLSL(#version 330 core
in vec3 vNormal;
in float vDensity;
in float vDepth;
uniform float uContourSpacing;
uniform float uContourStrength;
uniform float uLightAzimuth;
uniform float uLightElevation;
uniform float uAmbient;
uniform float uFog;
uniform float uExposure;
uniform int uPalette;
uniform int uContours;
uniform int uGrid;
uniform int uGlow;
uniform int uSamplePass;
in vec2 vGrid;
out vec4 aColor;
vec3 Palette(float h) {
   if(uPalette==1)
      return mix(vec3(0.015,0.12,0.26),vec3(0.08,0.94,0.80),
         pow(h,0.72));
   if(uPalette==2)
      return mix(vec3(0.09,0.045,0.28),vec3(1.0,0.54,0.14),
         pow(h,0.80));
   vec3 deep=vec3(0.012,0.09,0.20);
   vec3 cyan=vec3(0.015,0.82,0.87);
   vec3 gold=vec3(1.0,0.57,0.12);
   vec3 white=vec3(1.0,0.94,0.77);
   if(h<0.38)
      return mix(deep,cyan,smoothstep(0.0,0.38,h));
   if(h<0.79)
      return mix(cyan,gold,smoothstep(0.38,0.79,h));
   return mix(gold,white,smoothstep(0.79,1.0,h));
}
void main() {
   float density=clamp(vDensity,0.0,1.0);
   if(uSamplePass==2) {
      aColor=vec4(0.035,0.57,0.69,0.34);
      return;
   }
   if(uSamplePass==3) {
      aColor=vec4(0.01,0.91,1.0,0.95);
      return;
   }
   if(uSamplePass==1) {
      if(density<0.065)
         discard;
      vec2 q=gl_PointCoord*2.0-1.0;
      float r=dot(q,q);
      if(r>1.0)
         discard;
      vec3 tint=mix(vec3(0.0,0.72,0.94),
         vec3(1.0,0.75,0.32),smoothstep(0.30,0.95,density));
      float opacity=(1.0-smoothstep(0.04,1.0,r))*0.64;
      aColor=vec4(tint*1.5,opacity);
      return;
   }
   vec3 light=normalize(vec3(
      cos(uLightAzimuth)*cos(uLightElevation),
      sin(uLightAzimuth)*cos(uLightElevation),
      sin(uLightElevation)));
   vec3 normal=normalize(vNormal);
   float diffuse=max(dot(normal,light),0.0);
   float rim=pow(1.0-abs(normal.z),2.0);
   vec3 color=Palette(density)*(uAmbient+(1.0-uAmbient)*diffuse);
   if(uGlow!=0) {
      color+=Palette(density)*density*density*0.37;
      color+=vec3(0.0,0.34,0.39)*rim*density*0.4;
   }
   if(uGrid!=0) {
      vec2 grid=abs(fract(vGrid*1.5+0.5)-0.5);
      vec2 derivatives=fwidth(vGrid*1.5);
      vec2 lines=1.0-smoothstep(vec2(0.0),
         max(derivatives*1.3,vec2(0.012)),grid);
      float line=max(lines.x,lines.y);
      color=mix(color,vec3(0.05,0.40,0.54),
         line*(1.0-density)*0.26);
   }
   if(uContours!=0) {
      float spacing=max(0.025,uContourSpacing);
      float coordinate=density/spacing;
      float width=max(fwidth(coordinate)*1.0,0.012);
      float dist=abs(fract(coordinate+0.5)-0.5);
      float line=1.0-smoothstep(0.0,width,dist);
      vec3 tint=mix(vec3(0.18,0.95,1.0),
         vec3(1.0,0.97,0.83),smoothstep(0.45,0.85,density));
      color=mix(color,tint,line*uContourStrength);
   }
   float fog=1.0-exp(-uFog*max(0.0,vDepth-8.0)*0.035);
   color=mix(color,vec3(0.012,0.027,0.062),clamp(fog,0.0,0.75));
   color=vec3(1.0)-exp(-max(color,vec3(0.0))*uExposure);
   color=pow(color,vec3(1.0/2.2));
   aColor=vec4(color,1.0);
}
)GLSL";
      uProgram=Program(szVertex,szFragment);
      constexpr char const* szPostVertex=R"GLSL(#version 330 core
out vec2 vUV;
void main() {
   vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));
   vUV=p;
   gl_Position=vec4(p*2.0-1.0,0.0,1.0);
}
)GLSL";
      constexpr char const* szPostFragment=R"GLSL(#version 330 core
in vec2 vUV;
out vec4 aColor;
uniform sampler2D uScene;
uniform float uBloomStrength;
void main() {
   vec2 texel=1.0/vec2(textureSize(uScene,0));
   vec3 center=texture(uScene,vUV).rgb;
   vec3 halo=vec3(0.0);
   vec2 taps[8]=vec2[8](
      vec2(-1,-1),vec2(0,-1),vec2(1,-1),vec2(-1,0),
      vec2(1,0),vec2(-1,1),vec2(0,1),vec2(1,1));
   for(int i=0;i<8;++i) {
      vec3 neighbor=texture(uScene,vUV+taps[i]*texel*6.0).rgb;
      halo+=neighbor*max(max(neighbor.r,neighbor.g),neighbor.b);
   }
   halo*=0.125*uBloomStrength;
   vec3 color=center+halo*0.23;
   float radius=length((vUV-0.5)*vec2(1.0,0.8));
   float vignette=1.0-0.43*smoothstep(0.24,0.70,radius);
   color*=vignette;
   aColor=vec4(min(color,vec3(1.0)),1.0);
}
)GLSL";
      uPostProgram=Program(szPostVertex,szPostFragment);
      glGenVertexArrays(1,&uPostVAO);
      glGenVertexArrays(1,&uVAO);
      glGenBuffers(1,&uVBO);
      glGenBuffers(1,&uIBO);
      glBindVertexArray(uVAO);
      glBindBuffer(GL_ARRAY_BUFFER,uVBO);
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,uIBO);
      glEnableVertexAttribArray(0);
      glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(TerrainVertex),nullptr);
      glEnableVertexAttribArray(1);
      glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(TerrainVertex),
         reinterpret_cast<void const*>(3*sizeof(float)));
      glEnableVertexAttribArray(2);
      glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(TerrainVertex),
         reinterpret_cast<void const*>(6*sizeof(float)));
      glBindVertexArray(0);
      glGenVertexArrays(1,&uPointVAO);
      glGenBuffers(1,&uPointVBO);
      glBindVertexArray(uPointVAO);
      glBindBuffer(GL_ARRAY_BUFFER,uPointVBO);
      glEnableVertexAttribArray(0);
      glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(TerrainVertex),nullptr);
      glEnableVertexAttribArray(1);
      glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(TerrainVertex),
         reinterpret_cast<void const*>(3*sizeof(float)));
      glEnableVertexAttribArray(2);
      glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(TerrainVertex),
         reinterpret_cast<void const*>(6*sizeof(float)));
      glBindVertexArray(0);
      std::vector<TerrainVertex> vecGrid;
      auto Line=[&](float const flX0,float const flY0,
         float const flX1,float const flY1,float const flZ) {
         vecGrid.push_back({flX0,flY0,flZ,0,0,1,0});
         vecGrid.push_back({flX1,flY1,flZ,0,0,1,0});
      };
      for(int i=-8;i<=8;++i)
         Line(static_cast<float>(i),-6.0F,
            static_cast<float>(i),6.0F,-0.09F);
      for(int i=-6;i<=6;++i)
         Line(-8.0F,static_cast<float>(i),
            8.0F,static_cast<float>(i),-0.09F);
      iGridVertexCount=static_cast<GLsizei>(vecGrid.size());
      glGenVertexArrays(1,&uGridVAO);
      glGenBuffers(1,&uGridVBO);
      glBindVertexArray(uGridVAO);
      glBindBuffer(GL_ARRAY_BUFFER,uGridVBO);
      glBufferData(GL_ARRAY_BUFFER,
         static_cast<GLsizeiptr>(vecGrid.size()*sizeof(TerrainVertex)),
         vecGrid.data(),GL_STATIC_DRAW);
      glEnableVertexAttribArray(0);
      glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(TerrainVertex),nullptr);
      glEnableVertexAttribArray(1);
      glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(TerrainVertex),
         reinterpret_cast<void const*>(3*sizeof(float)));
      glEnableVertexAttribArray(2);
      glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(TerrainVertex),
         reinterpret_cast<void const*>(6*sizeof(float)));
      glBindVertexArray(0);
   }

   GeoTerrainGL(GeoTerrainGL const&)=delete;
   GeoTerrainGL& operator=(GeoTerrainGL const&)=delete;

   /** \brief Frees framebuffer, mesh buffers and program on the owning context. */
   ~GeoTerrainGL() {
      if(uPostProgram)glDeleteProgram(uPostProgram);
      if(uPostVAO)glDeleteVertexArrays(1,&uPostVAO);
      if(uPostFramebuffer)glDeleteFramebuffers(1,&uPostFramebuffer);
      if(uPostTexture)glDeleteTextures(1,&uPostTexture);
      if(uDepth)glDeleteRenderbuffers(1,&uDepth);
      if(uTexture)glDeleteTextures(1,&uTexture);
      if(uFramebuffer)glDeleteFramebuffers(1,&uFramebuffer);
      if(uGridVBO)glDeleteBuffers(1,&uGridVBO);
      if(uGridVAO)glDeleteVertexArrays(1,&uGridVAO);
      if(uPointVBO)glDeleteBuffers(1,&uPointVBO);
      if(uPointVAO)glDeleteVertexArrays(1,&uPointVAO);
      if(uIBO)glDeleteBuffers(1,&uIBO);
      if(uVBO)glDeleteBuffers(1,&uVBO);
      if(uVAO)glDeleteVertexArrays(1,&uVAO);
      if(uProgram)glDeleteProgram(uProgram);
   }

   /**
   \brief Uploads only the completed immutable native density field.
   \param theResult Actual fast_float/oneTBB/OpenMP result.
   \returns Nothing.
   \throw std::bad_alloc If index generation fails.
   */
   void Upload(TerrainSnapshot const& theResult) {
      int const iW=theResult.iGridWidth;
      int const iH=theResult.iGridHeight;
      std::vector<std::uint32_t> vecIndices;
      if(iW<2 || iH<2)return;
      vecIndices.reserve(static_cast<std::size_t>(iW-1)*(iH-1)*6);
      for(int y=0;y<iH-1;++y) {
         for(int x=0;x<iW-1;++x) {
            auto const u=static_cast<std::uint32_t>(y*iW+x);
            vecIndices.insert(vecIndices.end(),{
               u,u+static_cast<std::uint32_t>(iW),u+1,
               u+1,u+static_cast<std::uint32_t>(iW),
               u+static_cast<std::uint32_t>(iW)+1
            });
         }
      }
      iIndexCount=static_cast<GLsizei>(vecIndices.size());
      iSourcePointCount=static_cast<GLsizei>(theResult.vecSourceSamples.size());
      // GL_ELEMENT_ARRAY_BUFFER binding belongs to a VAO in GL 3.3 core.
      glBindVertexArray(uVAO);
      glBindBuffer(GL_ARRAY_BUFFER,uVBO);
      glBufferData(GL_ARRAY_BUFFER,
         static_cast<GLsizeiptr>(theResult.vecVertices.size()*
            sizeof(TerrainVertex)),theResult.vecVertices.data(),GL_DYNAMIC_DRAW);
      glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,uIBO);
      glBufferData(GL_ELEMENT_ARRAY_BUFFER,
         static_cast<GLsizeiptr>(vecIndices.size()*sizeof(std::uint32_t)),
         vecIndices.data(),GL_STATIC_DRAW);
      glBindVertexArray(0);
      glBindVertexArray(uPointVAO);
      glBindBuffer(GL_ARRAY_BUFFER,uPointVBO);
      glBufferData(GL_ARRAY_BUFFER,
         static_cast<GLsizeiptr>(theResult.vecSourceSamples.size()*
            sizeof(TerrainVertex)),theResult.vecSourceSamples.data(),
         GL_DYNAMIC_DRAW);
      glBindVertexArray(0);
   }

   /**
   \brief Renders the real height field with relief light, contours and haze.
   \param iRequestedWidth Offscreen output pixel width.
   \param iRequestedHeight Offscreen output pixel height.
   \param theAppearance Adjustable GPU-only effects.
   \param flYaw View azimuth.
   \param flPitch View elevation.
   \param flDistance Camera distance.
   \param flPanX Horizontal camera pan.
   \param flPanY Vertical camera pan.
   \returns Last completed OpenGL color texture.
   \throw std::runtime_error If FBO is incomplete.
   */
   [[nodiscard]] GLuint Render(int const iRequestedWidth,int const iRequestedHeight,
      TerrainAppearance const& theAppearance,float const flYaw,
      float const flPitch,float const flDistance,float const flPanX,
      float const flPanY) {
      EnsureSize(iRequestedWidth,iRequestedHeight);
      glBindFramebuffer(GL_FRAMEBUFFER,uFramebuffer);
      glViewport(0,0,iWidth,iHeight);
      glEnable(GL_DEPTH_TEST);
      glDepthFunc(GL_LESS);
      glEnable(GL_PROGRAM_POINT_SIZE);
      glClearColor(0.006F,0.015F,0.038F,1.0F);
      glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
      glUseProgram(uProgram);
      auto Float=[&](char const* szName,float flValue) {
         glUniform1f(glGetUniformLocation(uProgram,szName),flValue);
      };
      Float("uYaw",flYaw);
      Float("uPitch",flPitch);
      Float("uDistance",flDistance);
      Float("uAspect",static_cast<float>(iWidth)/std::max(1,iHeight));
      Float("uElevation",theAppearance.flElevation);
      glUniform2f(glGetUniformLocation(uProgram,"uPan"),flPanX,flPanY);
      Float("uContourSpacing",theAppearance.flContourSpacing);
      Float("uContourStrength",theAppearance.flContourStrength);
      Float("uLightAzimuth",theAppearance.flLightAzimuth);
      Float("uLightElevation",theAppearance.flLightElevation);
      Float("uAmbient",theAppearance.flAmbient);
      Float("uFog",theAppearance.flFog);
      Float("uExposure",theAppearance.flExposure);
      glUniform1i(glGetUniformLocation(uProgram,"uGrid"),
         theAppearance.bGrid?1:0);
      glUniform1i(glGetUniformLocation(uProgram,"uGlow"),
         theAppearance.bGlow?1:0);
      glUniform1i(glGetUniformLocation(uProgram,"uSamplePass"),0);
      glUniform1i(glGetUniformLocation(uProgram,"uPalette"),
         theAppearance.iPalette);
      glUniform1i(glGetUniformLocation(uProgram,"uContours"),
         theAppearance.bContours?1:0);
      glBindVertexArray(uVAO);
      if(theAppearance.bWireframe)
         glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);
      if(iIndexCount>0)
         glDrawElements(GL_TRIANGLES,iIndexCount,GL_UNSIGNED_INT,nullptr);
      glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
      if(theAppearance.bGrid) {
         glUniform1i(glGetUniformLocation(uProgram,"uSamplePass"),2);
         glEnable(GL_BLEND);
         glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
         glDepthMask(GL_FALSE);
         glBindVertexArray(uGridVAO);
         glDrawArrays(GL_LINES,0,iGridVertexCount);
         glDepthMask(GL_TRUE);
         glDisable(GL_BLEND);
         glBindVertexArray(uVAO);
      }
      if(theAppearance.bSamples && iSourcePointCount>0) {
         // Deterministically sampled genuine input addresses, uploaded once.
         glUniform1i(glGetUniformLocation(uProgram,"uSamplePass"),1);
         glEnable(GL_BLEND);
         glBlendFunc(GL_SRC_ALPHA,GL_ONE);
         glDepthMask(GL_FALSE);
         glBindVertexArray(uPointVAO);
         glDrawArrays(GL_POINTS,0,iSourcePointCount);
         glDepthMask(GL_TRUE);
         glDisable(GL_BLEND);
      }
      glBindVertexArray(0);
      if(theAppearance.bBloom) {
         glBindFramebuffer(GL_FRAMEBUFFER,uPostFramebuffer);
         glDisable(GL_DEPTH_TEST);
         glDisable(GL_BLEND);
         glUseProgram(uPostProgram);
         glActiveTexture(GL_TEXTURE0);
         glBindTexture(GL_TEXTURE_2D,uTexture);
         glUniform1i(glGetUniformLocation(uPostProgram,"uScene"),0);
         glUniform1f(glGetUniformLocation(uPostProgram,"uBloomStrength"),1.0F);
         glBindVertexArray(uPostVAO);
         glDrawArrays(GL_TRIANGLES,0,3);
         glBindVertexArray(0);
         glBindTexture(GL_TEXTURE_2D,0);
      }
      glBindFramebuffer(GL_FRAMEBUFFER,0);
      return theAppearance.bBloom?uPostTexture:uTexture;
   }
};
} // namespace adecc::geo
