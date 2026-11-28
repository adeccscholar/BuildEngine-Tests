#pragma once

#include <GL/glew.h>
#include "GpuRollingAverage.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>

/**
\brief Owns an offscreen OpenGL 3.3 GPU fragment-stage laboratory.
\details Renders a genuine GLSL full-screen triangle to an RGBA8 framebuffer.
   Uses a deferred GL_TIME_ELAPSED query so GPU timing does not stall the current
   render pass. It does not claim that a different native shader tool generated GLSL.
\note The owning OpenGLShowcase SDL context must outlive this object.
*/
class FullscreenEffect final {
   GLuint uProgram {};
   GLuint uVertexArray {};
   GLuint uFramebuffer {};
   GLuint uColor {};
   GLuint uQuery {};
   int iWidth {};
   int iHeight {};
   double flLastGpuMs {};
   adecc::graphics::GpuRollingAverage aGpuAverage {};
   bool bPendingQuery {};
   bool const bEnableTimerQueries;
   bool bCollectTiming {};
   std::uint64_t uCompletedSamples {};

   static GLuint Compile(GLenum const eType, char const* const szSource) {
      GLuint const uShader = glCreateShader(eType);
      glShaderSource(uShader, 1, &szSource, nullptr);
      glCompileShader(uShader);
      GLint iSuccess {};
      glGetShaderiv(uShader, GL_COMPILE_STATUS, &iSuccess);
      if(!iSuccess) {
         std::array<char, 8192> arrError {};
         glGetShaderInfoLog(uShader, static_cast<GLsizei>(arrError.size()), nullptr,
            arrError.data());
         glDeleteShader(uShader);
         throw std::runtime_error { std::string {"GLSL compile: "} + arrError.data() };
      }
      return uShader;
   }

   void Resize(int const iRequestedWidth, int const iRequestedHeight) {
      int const iNewWidth = std::clamp(iRequestedWidth, 1, 4096);
      int const iNewHeight = std::clamp(iRequestedHeight, 1, 4096);
      if(iWidth == iNewWidth && iHeight == iNewHeight) return;
      iWidth = iNewWidth;
      iHeight = iNewHeight;
      glBindTexture(GL_TEXTURE_2D, uColor);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, iWidth, iHeight,
         0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
      glBindFramebuffer(GL_FRAMEBUFFER, uFramebuffer);
      glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
         GL_TEXTURE_2D, uColor, 0);
      if(glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
         throw std::runtime_error { "FullscreenEffect framebuffer incomplete" };
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
   }

public:
   /**
   \brief Initializes the actual OpenGL renderer with a supplied GLSL program.
   \details No generated concept image is used as rendered output.
   \param svFragment Source of an original OpenGL 3.3 fragment program.
   \param bEnableQueries Enables GL_TIME_ELAPSED timing; false for isolation probes.
   \param bStartTiming Whether to issue GPU timing queries from the first frame.
   \throw std::runtime_error On shader, program or framebuffer failure.
   */
   explicit FullscreenEffect(std::string_view const svFragment,
      bool const bEnableQueries = true,
      bool const bStartTiming = true) : bEnableTimerQueries(bEnableQueries),
      bCollectTiming(bStartTiming) {
      static constexpr char szVertex[] = R"(#version 330 core
         out vec2 vUV;
         void main() {
            vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
            vUV = p * 0.5;
            gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
         })";
      std::string const strFragment { svFragment };
      GLuint const uVertex = Compile(GL_VERTEX_SHADER, szVertex);
      GLuint const uFragment = Compile(GL_FRAGMENT_SHADER, strFragment.c_str());
      uProgram = glCreateProgram();
      glAttachShader(uProgram, uVertex);
      glAttachShader(uProgram, uFragment);
      glLinkProgram(uProgram);
      glDeleteShader(uVertex);
      glDeleteShader(uFragment);
      GLint iLinked {};
      glGetProgramiv(uProgram, GL_LINK_STATUS, &iLinked);
      if(!iLinked) {
         std::array<char, 8192> arrError {};
         glGetProgramInfoLog(uProgram, static_cast<GLsizei>(arrError.size()), nullptr,
            arrError.data());
         throw std::runtime_error { std::string { "GLSL link: " } + arrError.data() };
      }
      glGenVertexArrays(1, &uVertexArray);
      glGenFramebuffers(1, &uFramebuffer);
      glGenTextures(1, &uColor);
      glBindTexture(GL_TEXTURE_2D, uColor);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      if(bEnableTimerQueries)
         glGenQueries(1, &uQuery);
   }

   FullscreenEffect(FullscreenEffect const&) = delete;
   FullscreenEffect& operator=(FullscreenEffect const&) = delete;

   ~FullscreenEffect() {
      if(uQuery) glDeleteQueries(1, &uQuery);
      if(uColor) glDeleteTextures(1, &uColor);
      if(uFramebuffer) glDeleteFramebuffers(1, &uFramebuffer);
      if(uVertexArray) glDeleteVertexArrays(1, &uVertexArray);
      if(uProgram) glDeleteProgram(uProgram);
   }

   /**
   \brief Renders the next offscreen frame.
   \details The deferred timer query reports completed GPU work without a forced
      query-result wait. Time zero means that no result is available yet.
   \param iRequestedWidth Output width.
   \param iRequestedHeight Output height.
   \param flTime Animation time in seconds.
   \param flComplexity User-controlled scene complexity.
   \param flOrbit Angular camera orbit.
   \returns OpenGL texture handle for the official ImGui OpenGL backend.
   \throw std::runtime_error If the framebuffer cannot be completed.
   */
   [[nodiscard]] GLuint Render(int const iRequestedWidth,
      int const iRequestedHeight, float const flTime,
      float const flComplexity, float const flOrbit) {
      Resize(iRequestedWidth, iRequestedHeight);
      (void)PollCompletedSample();

      glBindFramebuffer(GL_FRAMEBUFFER, uFramebuffer);
      glViewport(0, 0, iWidth, iHeight);
      glDisable(GL_DEPTH_TEST);
      glUseProgram(uProgram);
      glUniform2f(glGetUniformLocation(uProgram, "uResolution"),
         static_cast<float>(iWidth), static_cast<float>(iHeight));
      glUniform1f(glGetUniformLocation(uProgram, "uTime"), flTime);
      glUniform1f(glGetUniformLocation(uProgram, "uComplexity"), flComplexity);
      glUniform1f(glGetUniformLocation(uProgram, "uOrbit"), flOrbit);
      glBindVertexArray(uVertexArray);
      bool const bIssueQuery=bEnableTimerQueries && bCollectTiming && !bPendingQuery;
      if(bIssueQuery)
         glBeginQuery(GL_TIME_ELAPSED, uQuery);
      glDrawArrays(GL_TRIANGLES, 0, 3);
      if(bIssueQuery) {
         glEndQuery(GL_TIME_ELAPSED);
         bPendingQuery = true;
      }
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      return uColor;
   }

   /**
   \brief Begins a measurement period after unmeasured warm-up frames.
   \details No queries are issued during warm-up, so no prior GPU duration
      can contaminate the sample population. The existing GL timer is reused.
   \returns Nothing.
   \throw Nothing.
   \pre The previous frame has completed and GPU timing is currently disabled.
   \post CompletedSamples is zero and the next Render may issue the first query.
   */
   void StartMeasurement() noexcept {
      ResetStatistics();
      bCollectTiming=true;
   }

   /**
   \brief Retrieves an available completed timer query without issuing a draw.
   \details Supports benchmark isolation by fetching the current GPU pass after
      glFinish, not by rendering an extra frame. Unsupported or perpetually
      unavailable queries remain unmeasured rather than being imputed.
   \returns True only when a positive finite GPU duration was completed.
   \throw Nothing intentionally.
   */
   [[nodiscard]] bool PollCompletedSample() noexcept {
      if(!bEnableTimerQueries || !bPendingQuery || !uQuery)
         return false;
      GLuint uAvailable {};
      glGetQueryObjectuiv(uQuery,GL_QUERY_RESULT_AVAILABLE,&uAvailable);
      if(!uAvailable)
         return false;
      GLuint64 uElapsed {};
      glGetQueryObjectui64v(uQuery,GL_QUERY_RESULT,&uElapsed);
      bPendingQuery=false;
      double const flMilliseconds=static_cast<double>(uElapsed)/1000000.0;
      if(!std::isfinite(flMilliseconds) || flMilliseconds<=0.0)
         return false;
      flLastGpuMs=flMilliseconds;
      aGpuAverage.Add(flLastGpuMs);
      ++uCompletedSamples;
      return true;
   }

   /** \brief Returns the last completed, nonblocking GPU timer result. */
   [[nodiscard]] double GpuMilliseconds() const noexcept {
      return flLastGpuMs;
   }

   /** \brief Returns the number of completed, nonblocking GPU timing samples. */
   [[nodiscard]] std::uint64_t CompletedSamples() const noexcept {
      return uCompletedSamples;
   }

   /**
   \brief Returns the mean GPU time of the last 64 completed shader passes.
   \details Only completed finite timing values enter the ring.
   \returns GPU milliseconds, or zero before a completed sample.
   \throw Nothing.
   */
   [[nodiscard]] double AverageMilliseconds() const noexcept {
      return aGpuAverage.MeanMilliseconds();
   }

   /**
   \brief Resets measurements when a new rendering workload starts.
   \details A backend change creates a new process and thus a new instance.
   \returns Nothing.
   \throw Nothing.
   */
   void ResetStatistics() noexcept {
      aGpuAverage.Reset();
      flLastGpuMs=0.0;
      uCompletedSamples=0;
   }
};
