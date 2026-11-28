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
};

/**
\brief Renders real address-density vertices with native managed Mesa GL 3.3.
\details A dedicated RGBA8/depth24 framebuffer holds the image while SDL/ImGui
   displays its completed texture. Height-field density, vertex normals and
   indexed topology come exclusively from the asynchronous numerical pipeline.
*/
class GeoTerrainGL final {
   GLuint uProgram {};
   GLuint uVAO {},uVBO {},uIBO {};
   GLuint uFramebuffer {},uTexture {},uDepth {};
   GLsizei iIndexCount {};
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
      uDepth=uTexture=uFramebuffer=0;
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
out vec3 vNormal;
out float vDensity;
out float vDepth;
void main() {
   float cy=cos(uYaw),sy=sin(uYaw),cp=cos(uPitch),sp=sin(uPitch);
   vec3 p=aPosition;
   p.z*=uElevation;
   vec3 n=normalize(vec3(aNormal.xy,aNormal.z/uElevation));
   mat3 spin=mat3(cy,sy,0.0,-sy,cy,0.0,0.0,0.0,1.0);
   mat3 tilt=mat3(1.0,0.0,0.0,0.0,cp,sp,0.0,-sp,cp);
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
out vec4 aColor;
vec3 Palette(float h) {
   if(uPalette==1) {
      return mix(vec3(0.04,0.11,0.22),vec3(0.14,0.80,0.75),pow(h,0.65));
   }
   if(uPalette==2) {
      return mix(vec3(0.12,0.06,0.29),vec3(1.0,0.57,0.19),pow(h,0.75));
   }
   vec3 a=vec3(0.03,0.09,0.24);
   vec3 b=vec3(0.07,0.64,0.57);
   vec3 c=vec3(0.98,0.70,0.26);
   vec3 d=vec3(1.0,0.93,0.76);
   return h<0.42?mix(a,b,h/0.42):
      h<0.80?mix(b,c,(h-0.42)/0.38):mix(c,d,(h-0.80)/0.20);
}
void main() {
   float density=clamp(vDensity,0.0,1.0);
   vec3 light=normalize(vec3(
      cos(uLightAzimuth)*cos(uLightElevation),
      sin(uLightAzimuth)*cos(uLightElevation),
      sin(uLightElevation)));
   vec3 normal=normalize(vNormal);
   float diffuse=max(dot(normal,light),0.0);
   float shade=uAmbient+(1.0-uAmbient)*diffuse;
   vec3 color=Palette(density)*shade;
   if(uContours!=0) {
      float spacing=max(0.025,uContourSpacing);
      float coordinate=density/spacing;
      float width=max(fwidth(coordinate)*1.4,0.018);
      float line=1.0-smoothstep(0.0,width,
         abs(fract(coordinate+0.5)-0.5));
      color=mix(color,vec3(0.88,0.98,0.96),
         line*uContourStrength);
   }
   float fog=1.0-exp(-uFog*max(0.0,vDepth-8.0)*0.035);
   color=mix(color,vec3(0.027,0.06,0.13),clamp(fog,0.0,0.85));
   color=vec3(1.0)-exp(-max(color,vec3(0.0))*uExposure);
   color=pow(color,vec3(1.0/2.2));
   aColor=vec4(color,1.0);
}
)GLSL";
      uProgram=Program(szVertex,szFragment);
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
   }

   GeoTerrainGL(GeoTerrainGL const&)=delete;
   GeoTerrainGL& operator=(GeoTerrainGL const&)=delete;

   /** \brief Frees framebuffer, mesh buffers and program on the owning context. */
   ~GeoTerrainGL() {
      if(uDepth)glDeleteRenderbuffers(1,&uDepth);
      if(uTexture)glDeleteTextures(1,&uTexture);
      if(uFramebuffer)glDeleteFramebuffers(1,&uFramebuffer);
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
      glClearColor(0.025F,0.04F,0.095F,1.0F);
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
      glBindVertexArray(0);
      glBindFramebuffer(GL_FRAMEBUFFER,0);
      return uTexture;
   }
};
} // namespace adecc::geo
