#pragma once

#include "AsyncGalaxy.h"
#include <GL/glew.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <vector>

namespace adecc::galaxy {

/** \brief Pure graphics settings; none affect the CPU gravitational model. */
struct GalaxyVisual {
   float flPointSize {1.4F};
   float flGlow {1.2F};
   float flTwinkle {0.35F};
   float flNebula {0.45F};
   float flTrail {0.84F};
   float flExposure {1.25F};
   float flColorTemperature {0.45F};
   float flTime {};
};

/**
\brief Original GLSL 3.30 point-sprite galaxy and feedback trails.
\details Two RGBA16F render targets alternate; the new target receives
   an attenuation of the previously completed scene plus an analytical
   colored nebula, then real OpenMP-generated stellar positions.
   No fabricated galaxy particle positions, physics or GPU compute
   are used. The GUI can draw the last complete texture at any size.
*/
class GalaxyRenderer final {
   struct Frame {
      GLuint uFramebuffer {};
      GLuint uColor {};
   };
   std::array<Frame,2> arrFrames {};
   GLuint uPointProgram {};
   GLuint uBackdropProgram {};
   GLuint uToneMapProgram {};
   GLuint uPresentationFbo {};
   GLuint uPresentationTexture {};
   GLuint uStarVao {};
   GLuint uStarVbo {};
   GLuint uFullscreenVao {};
   int iWidth {};
   int iHeight {};
   int iFront {};
   GLsizei iStarCount {};
   bool bHistoryValid {};

   /**
   \brief Compiles and links one managed OpenGL 3.3 shader program.
   \param szVertex GLSL vertex source.
   \param szFragment GLSL fragment source.
   \returns Linked OpenGL program handle.
   \throw std::runtime_error On compilation or link failure.
   */
   [[nodiscard]] static GLuint Compile(char const* const szVertex,
      char const* const szFragment) {
      auto CompileStage=[](GLenum const eType,char const* const szSource) -> GLuint {
         GLuint const uShader=glCreateShader(eType);
         glShaderSource(uShader,1,&szSource,nullptr);
         glCompileShader(uShader);
         GLint iStatus {};
         glGetShaderiv(uShader,GL_COMPILE_STATUS,&iStatus);
         if(!iStatus) {
            std::array<char,4096> arrMessage {};
            glGetShaderInfoLog(uShader,static_cast<GLsizei>(arrMessage.size()),
               nullptr,arrMessage.data());
            glDeleteShader(uShader);
            throw std::runtime_error {
               std::format("Galaxy GLSL compilation: {}",arrMessage.data())};
         }
         return uShader;
      };
      GLuint const uVertex=CompileStage(GL_VERTEX_SHADER,szVertex);
      GLuint uFragment {};
      try {
         uFragment=CompileStage(GL_FRAGMENT_SHADER,szFragment);
      }
      catch(...) {
         glDeleteShader(uVertex);
         throw;
      }
      GLuint const uProgram=glCreateProgram();
      glAttachShader(uProgram,uVertex);
      glAttachShader(uProgram,uFragment);
      glLinkProgram(uProgram);
      glDeleteShader(uVertex);
      glDeleteShader(uFragment);
      GLint iStatus {};
      glGetProgramiv(uProgram,GL_LINK_STATUS,&iStatus);
      if(!iStatus) {
         std::array<char,4096> arrMessage {};
         glGetProgramInfoLog(uProgram,static_cast<GLsizei>(arrMessage.size()),
            nullptr,arrMessage.data());
         glDeleteProgram(uProgram);
         throw std::runtime_error {
            std::format("Galaxy GLSL program link: {}",arrMessage.data())};
      }
      return uProgram;
   }

   /**
   \brief Allocates two identical floating-point rendering surfaces.
   \param iRequestedWidth Requested scene width.
   \param iRequestedHeight Requested scene height.
   \returns Nothing.
   \throw std::runtime_error For framebuffer allocation failure.
   */
   void EnsureSize(int const iRequestedWidth,int const iRequestedHeight) {
      int const iNewWidth=std::clamp(iRequestedWidth,1,4096);
      int const iNewHeight=std::clamp(iRequestedHeight,1,4096);
      if(iNewWidth==iWidth && iNewHeight==iHeight)
         return;
      for(Frame& aFrame:arrFrames) {
         if(aFrame.uColor)glDeleteTextures(1,&aFrame.uColor);
         if(aFrame.uFramebuffer)glDeleteFramebuffers(1,&aFrame.uFramebuffer);
         aFrame={};
      }
      if(uPresentationTexture)glDeleteTextures(1,&uPresentationTexture);
      if(uPresentationFbo)glDeleteFramebuffers(1,&uPresentationFbo);
      uPresentationTexture=uPresentationFbo=0;
      iWidth=iNewWidth;
      iHeight=iNewHeight;
      for(Frame& aFrame:arrFrames) {
         glGenFramebuffers(1,&aFrame.uFramebuffer);
         glGenTextures(1,&aFrame.uColor);
         glBindTexture(GL_TEXTURE_2D,aFrame.uColor);
         glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,iWidth,iHeight,0,
            GL_RGBA,GL_FLOAT,nullptr);
         glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
         glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
         glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
         glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
         glBindFramebuffer(GL_FRAMEBUFFER,aFrame.uFramebuffer);
         glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,aFrame.uColor,0);
         if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error {"Galaxy RGBA16F framebuffer incomplete"};
      }
      // The UI displays a separately tone-mapped LDR image rather than
      // clipping the HDR trail buffer directly in the default framebuffer.
      glGenFramebuffers(1,&uPresentationFbo);
      glGenTextures(1,&uPresentationTexture);
      glBindTexture(GL_TEXTURE_2D,uPresentationTexture);
      glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,iWidth,iHeight,0,
         GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
      glBindFramebuffer(GL_FRAMEBUFFER,uPresentationFbo);
      glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,
         GL_TEXTURE_2D,uPresentationTexture,0);
      if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)
         throw std::runtime_error {"Galaxy presentation RGBA8 framebuffer incomplete"};
      glBindFramebuffer(GL_FRAMEBUFFER,0);
      bHistoryValid=false;
      iFront=0;
   }

public:
   /** \brief Creates shader programs, static VAOs and the stellar VBO. */
   GalaxyRenderer() {
      constexpr char const* szStarVertex=R"GLSL(#version 330 core
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aTint;
layout(location=2) in float aBrightness;
uniform float uTilt;
uniform float uSpin;
uniform float uDistance;
uniform float uAspect;
uniform vec2 uPan;
uniform float uPointSize;
uniform float uTwinkle;
uniform float uTime;
uniform float uColorTemperature;
out vec3 vColor;
out float vBrightness;
void main() {
   float c=cos(uSpin),s=sin(uSpin),a=cos(uTilt),b=sin(uTilt);
   vec3 p=vec3(c*aPosition.x-s*aPosition.y,
      s*aPosition.x+c*aPosition.y,aPosition.z);
   p=vec3(p.x,a*p.y-b*p.z,b*p.y+a*p.z);
   float z=max(0.8,uDistance-p.z);
   gl_Position=vec4(p.x/(z*uAspect)+uPan.x,
      p.y/z+uPan.y,0.5,1.0);
   float flicker=1.0+uTwinkle*0.28*
      sin(uTime*2.9+dot(aPosition,vec3(18.7,21.9,11.3)));
   vBrightness=aBrightness*flicker;
   vColor=mix(aTint,vec3(aTint.r*1.15,aTint.g*0.87,
      aTint.b*0.72),uColorTemperature);
   gl_PointSize=clamp((22.0/z)*uPointSize*
      (0.60+aBrightness)*flicker,1.0,28.0);
}
)GLSL";
      constexpr char const* szStarFragment=R"GLSL(#version 330 core
in vec3 vColor;
in float vBrightness;
uniform float uGlow;
uniform float uExposure;
out vec4 aColor;
void main() {
   vec2 p=gl_PointCoord*2.0-1.0;
   float r2=dot(p,p);
   if(r2>1.0)discard;
   float core=exp(-24.0*r2);
   float halo=exp(-5.6*r2)*uGlow;
   float spark=pow(max(0.0,1.0-abs(p.x*p.y)),22.0)*
      exp(-15.0*r2)*0.12;
   float v=(core*1.6+halo*0.35+spark)*vBrightness*uExposure;
   aColor=vec4(vColor*v,1.0);
}
)GLSL";
      constexpr char const* szBackdropVertex=R"GLSL(#version 330 core
out vec2 vUv;
void main() {
   vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
   vUv=p;
   gl_Position=vec4(p*2.0-1.0,0.0,1.0);
}
)GLSL";
      constexpr char const* szBackdropFragment=R"GLSL(#version 330 core
in vec2 vUv;
uniform sampler2D uPrevious;
uniform float uDecay;
uniform float uNebula;
uniform float uTime;
out vec4 aColor;
void main() {
   vec2 p=(vUv-0.5)*vec2(1.50,1.0);
   float r=length(p);
   float theta=atan(p.y,p.x);
   float swirl=sin(theta*4.0-r*15.0+uTime*0.055);
   float dust=sin(p.x*21.0+p.y*10.0+sin(theta*3.0)*2.0);
   float cloud=exp(-r*r*4.2)*
      (0.45+0.35*swirl+0.20*dust);
   vec3 nebula=mix(vec3(0.008,0.012,0.035),
      vec3(0.08,0.025,0.14),clamp(cloud,0.0,1.0));
   nebula+=vec3(0.03,0.09,0.16)*max(cloud,0.0)*uNebula;
   float core=exp(-r*r*45.0);
   nebula+=vec3(0.18,0.15,0.19)*core*uNebula;
   vec3 previous=uDecay>0.0?texture(uPrevious,vUv).rgb:vec3(0.0);
   aColor=vec4(previous*uDecay+nebula*(1.0-uDecay),1.0);
}
)GLSL";
      uPointProgram=Compile(szStarVertex,szStarFragment);
      constexpr char const* szToneMapFragment=R"GLSL(#version 330 core
in vec2 vUv;
uniform sampler2D uHDR;
out vec4 aColor;
void main() {
   vec3 hdr=max(texture(uHDR,vUv).rgb,vec3(0.0));
   vec3 mapped=vec3(1.0)-exp(-hdr*0.88);
   mapped=pow(mapped,vec3(1.0/2.2));
   float radius=length((vUv-0.5)*vec2(1.22,0.94));
   mapped*=1.0-0.25*smoothstep(0.38,0.84,radius);
   aColor=vec4(clamp(mapped,vec3(0.0),vec3(1.0)),1.0);
}
)GLSL";
      uBackdropProgram=Compile(szBackdropVertex,szBackdropFragment);
      uToneMapProgram=Compile(szBackdropVertex,szToneMapFragment);
      glGenVertexArrays(1,&uStarVao);
      glGenBuffers(1,&uStarVbo);
      glBindVertexArray(uStarVao);
      glBindBuffer(GL_ARRAY_BUFFER,uStarVbo);
      glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(DisplayStar),nullptr);
      glEnableVertexAttribArray(0);
      glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(DisplayStar),
         reinterpret_cast<void const*>(3*sizeof(float)));
      glEnableVertexAttribArray(1);
      glVertexAttribPointer(2,1,GL_FLOAT,GL_FALSE,sizeof(DisplayStar),
         reinterpret_cast<void const*>(6*sizeof(float)));
      glEnableVertexAttribArray(2);
      glBindVertexArray(0);
      glGenVertexArrays(1,&uFullscreenVao);
      glEnable(GL_PROGRAM_POINT_SIZE);
   }

   GalaxyRenderer(GalaxyRenderer const&)=delete;
   GalaxyRenderer& operator=(GalaxyRenderer const&)=delete;

   /** \brief Releases programs, VBO, VAOs and both FBO textures. */
   ~GalaxyRenderer() {
      if(uPresentationTexture)glDeleteTextures(1,&uPresentationTexture);
      if(uPresentationFbo)glDeleteFramebuffers(1,&uPresentationFbo);
      for(Frame& aFrame:arrFrames) {
         if(aFrame.uColor)glDeleteTextures(1,&aFrame.uColor);
         if(aFrame.uFramebuffer)glDeleteFramebuffers(1,&aFrame.uFramebuffer);
      }
      if(uFullscreenVao)glDeleteVertexArrays(1,&uFullscreenVao);
      if(uStarVbo)glDeleteBuffers(1,&uStarVbo);
      if(uStarVao)glDeleteVertexArrays(1,&uStarVao);
      if(uToneMapProgram)glDeleteProgram(uToneMapProgram);
      if(uBackdropProgram)glDeleteProgram(uBackdropProgram);
      if(uPointProgram)glDeleteProgram(uPointProgram);
   }

   /**
   \brief Uploads a completed numerical star snapshot to the GPU.
   \param theSnapshot Immutable OpenMP-produced positions and colors.
   \returns Nothing.
   \throw Nothing.
   */
   void Upload(FrameSnapshot const& theSnapshot) noexcept {
      iStarCount=static_cast<GLsizei>(theSnapshot.vecStars.size());
      glBindBuffer(GL_ARRAY_BUFFER,uStarVbo);
      glBufferData(GL_ARRAY_BUFFER,
         static_cast<GLsizeiptr>(theSnapshot.vecStars.size()*sizeof(DisplayStar)),
         theSnapshot.vecStars.data(),GL_STREAM_DRAW);
   }

   /** \brief Invalidates previous trail history when simulation resets. */
   void ResetTrails() noexcept { bHistoryValid=false; }

   /**
   \brief Renders actual stars and visual effects into an offscreen texture.
   \param iRequestedWidth Output resolution in pixels.
   \param iRequestedHeight Output resolution in pixels.
   \param theVisual Current optical effects.
   \param flTilt Camera elevation.
   \param flSpin Camera azimuth.
   \param flDistance Perspective distance.
   \param flPanX Horizontal camera offset.
   \param flPanY Vertical camera offset.
   \returns Native GL texture handle of the completed FBO.
   \throw std::runtime_error If framebuffer allocation fails.
   */
   [[nodiscard]] GLuint Render(int const iRequestedWidth,
      int const iRequestedHeight,GalaxyVisual const& theVisual,
      float const flTilt,float const flSpin,float const flDistance,
      float const flPanX,float const flPanY) {
      EnsureSize(iRequestedWidth,iRequestedHeight);
      int const iNext=1-iFront;
      glBindFramebuffer(GL_FRAMEBUFFER,arrFrames[iNext].uFramebuffer);
      glViewport(0,0,iWidth,iHeight);
      glDisable(GL_DEPTH_TEST);
      glDisable(GL_BLEND);
      glUseProgram(uBackdropProgram);
      glActiveTexture(GL_TEXTURE0);
      glBindTexture(GL_TEXTURE_2D,arrFrames[iFront].uColor);
      glUniform1i(glGetUniformLocation(uBackdropProgram,"uPrevious"),0);
      glUniform1f(glGetUniformLocation(uBackdropProgram,"uDecay"),
         bHistoryValid?theVisual.flTrail:0.0F);
      glUniform1f(glGetUniformLocation(uBackdropProgram,"uNebula"),
         theVisual.flNebula);
      glUniform1f(glGetUniformLocation(uBackdropProgram,"uTime"),
         theVisual.flTime);
      glBindVertexArray(uFullscreenVao);
      glDrawArrays(GL_TRIANGLES,0,3);
      glUseProgram(uPointProgram);
      glUniform1f(glGetUniformLocation(uPointProgram,"uTilt"),flTilt);
      glUniform1f(glGetUniformLocation(uPointProgram,"uSpin"),flSpin);
      glUniform1f(glGetUniformLocation(uPointProgram,"uDistance"),flDistance);
      glUniform1f(glGetUniformLocation(uPointProgram,"uAspect"),
         static_cast<float>(iWidth)/static_cast<float>(iHeight));
      glUniform2f(glGetUniformLocation(uPointProgram,"uPan"),flPanX,flPanY);
      glUniform1f(glGetUniformLocation(uPointProgram,"uPointSize"),
         theVisual.flPointSize);
      glUniform1f(glGetUniformLocation(uPointProgram,"uGlow"),
         theVisual.flGlow);
      glUniform1f(glGetUniformLocation(uPointProgram,"uTwinkle"),
         theVisual.flTwinkle);
      glUniform1f(glGetUniformLocation(uPointProgram,"uExposure"),
         theVisual.flExposure);
      glUniform1f(glGetUniformLocation(uPointProgram,"uTime"),
         theVisual.flTime);
      glUniform1f(glGetUniformLocation(uPointProgram,"uColorTemperature"),
         theVisual.flColorTemperature);
      glEnable(GL_BLEND);
      glBlendFunc(GL_ONE,GL_ONE);
      glBindVertexArray(uStarVao);
      glDrawArrays(GL_POINTS,0,iStarCount);
      glDisable(GL_BLEND);
      glBindFramebuffer(GL_FRAMEBUFFER,uPresentationFbo);
      glViewport(0,0,iWidth,iHeight);
      glUseProgram(uToneMapProgram);
      glActiveTexture(GL_TEXTURE0);
      glBindTexture(GL_TEXTURE_2D,arrFrames[iNext].uColor);
      glUniform1i(glGetUniformLocation(uToneMapProgram,"uHDR"),0);
      glBindVertexArray(uFullscreenVao);
      glDrawArrays(GL_TRIANGLES,0,3);
      glBindVertexArray(0);
      glBindFramebuffer(GL_FRAMEBUFFER,0);
      iFront=iNext;
      bHistoryValid=true;
      return uPresentationTexture;
   }
};

} // namespace adecc::galaxy
