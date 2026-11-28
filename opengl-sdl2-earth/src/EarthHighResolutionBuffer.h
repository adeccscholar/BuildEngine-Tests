#pragma once

#include <GL/glew.h>
#include <algorithm>

/**
\brief Owns a genuine supersampled OpenGL scene framebuffer.
\details Hardware OpenGL can draw the unmodified Earth/Logo shader scene
   at a larger color/depth framebuffer resolution and downsample it to the
   SDL default framebuffer using glBlitFramebuffer. The native 2D settings
   and hamburger menu are drawn after the resolve, at readable screen size.
\note The object must be destroyed before its owning OpenGL context.
*/
class EarthHighResolutionBuffer final {
   GLuint uFramebuffer {},uTexture {},uDepth {};
   int iWidth {},iHeight {};
public:
   EarthHighResolutionBuffer()=default;
   EarthHighResolutionBuffer(EarthHighResolutionBuffer const&)=delete;
   EarthHighResolutionBuffer& operator=(EarthHighResolutionBuffer const&)=delete;

   /** \brief Releases the GL color and depth attachments on the owning thread. */
   ~EarthHighResolutionBuffer() noexcept {
      if(uDepth)glDeleteRenderbuffers(1,&uDepth);
      if(uTexture)glDeleteTextures(1,&uTexture);
      if(uFramebuffer)glDeleteFramebuffers(1,&uFramebuffer);
   }

   /**
   \brief Allocates or reuses an offscreen RGBA8/depth24 framebuffer.
   \param iRequestedWidth Desired drawing width.
   \param iRequestedHeight Desired drawing height.
   \returns True if a complete framebuffer is bound for scene drawing.
   \throw Nothing.
   */
   [[nodiscard]] bool Bind(int const iRequestedWidth,
      int const iRequestedHeight) noexcept {
      int const iW=std::clamp(iRequestedWidth,1,4096);
      int const iH=std::clamp(iRequestedHeight,1,4096);
      if(!uFramebuffer || iW!=iWidth || iH!=iHeight) {
         if(uDepth)glDeleteRenderbuffers(1,&uDepth);
         if(uTexture)glDeleteTextures(1,&uTexture);
         if(uFramebuffer)glDeleteFramebuffers(1,&uFramebuffer);
         uFramebuffer=uTexture=uDepth=0;
         iWidth=iW;iHeight=iH;
         glGenFramebuffers(1,&uFramebuffer);
         glGenTextures(1,&uTexture);
         glGenRenderbuffers(1,&uDepth);
         if(!uFramebuffer || !uTexture || !uDepth)
            return false;
         glBindTexture(GL_TEXTURE_2D,uTexture);
         glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,iWidth,iHeight,0,
            GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
         glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
         glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
         glBindRenderbuffer(GL_RENDERBUFFER,uDepth);
         glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,
            iWidth,iHeight);
         glBindFramebuffer(GL_FRAMEBUFFER,uFramebuffer);
         glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D,uTexture,0);
         glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,
            GL_RENDERBUFFER,uDepth);
         if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) {
            glBindFramebuffer(GL_FRAMEBUFFER,0);
            return false;
         }
      }
      glBindFramebuffer(GL_FRAMEBUFFER,uFramebuffer);
      glViewport(0,0,iWidth,iHeight);
      return true;
   }

   /**
   \brief Downsamples the finished native scene to the SDL backbuffer.
   \param iDisplayWidth Drawable pixel width.
   \param iDisplayHeight Drawable pixel height.
   \returns Nothing.
   \throw Nothing.
   */
   void Resolve(int const iDisplayWidth,int const iDisplayHeight) const noexcept {
      glBindFramebuffer(GL_READ_FRAMEBUFFER,uFramebuffer);
      glBindFramebuffer(GL_DRAW_FRAMEBUFFER,0);
      glBlitFramebuffer(0,0,iWidth,iHeight,0,0,iDisplayWidth,iDisplayHeight,
         GL_COLOR_BUFFER_BIT,GL_LINEAR);
      glBindFramebuffer(GL_FRAMEBUFFER,0);
      glViewport(0,0,iDisplayWidth,iDisplayHeight);
   }
};
