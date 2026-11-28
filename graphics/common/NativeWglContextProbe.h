#pragma once

#include "ManagedMesaWglProbe.h"

#include <GL/glew.h>
#include <windows.h>

#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

namespace adecc::graphics {

/**
\brief Performs a native WGL context probe without SDL2 or Dear ImGui.
\details The upstream SDL 2.32.10 WIN_GL_LoadLibrary function invokes
   WIN_GL_InitExtensions before it returns. That internal routine creates
   a temporary Win32 window, chooses a pixel format and calls the actual
   WGL context functions. This isolated probe exercises those boundaries
   independently using precisely the BuildEngine-staged Mesa DLLs.
\note The existing CLI supervisor terminates any blocked child. A successful
   native context does not by itself establish an SDL or GPU benchmark PASS.
*/
class NativeWglContextProbe final {
public:
   using TraceCallback=void (*)(std::string_view);

private:
   inline static constexpr wchar_t const* wszWindowClass=
      L"adecc.BuildEngine.MesaWglContextProbe";

   ManagedMesaWglProbe theModules;
   TraceCallback pTrace;
   HINSTANCE hInstance {};
   HWND hWindow {};
   HDC hDC {};
   HGLRC hContext {};
   ATOM uWindowClass {};

   using CreateContextFn=HGLRC (WINAPI*)(HDC);
   using MakeCurrentFn=BOOL (WINAPI*)(HDC,HGLRC);
   using DeleteContextFn=BOOL (WINAPI*)(HGLRC);
   using GetStringFn=GLubyte const* (APIENTRY*)(GLenum);

   CreateContextFn fnCreateContext {};
   MakeCurrentFn fnMakeCurrent {};
   DeleteContextFn fnDeleteContext {};

   /**
   \brief Reports a before-call checkpoint and its completed counterpart.
   \details The trace callback performs synchronous flushed output.
   \param svStage Native operation identifier.
   \param bBegin True before the native operation, false after completion.
   \returns Nothing.
   \throw Nothing, provided by the noexcept diagnostic callback.
   */
   void Trace(std::string_view const svStage,bool const bBegin) const {
      pTrace(std::format("SHOWCASE|WGL_CONTEXT|{}|{}",
         svStage,bBegin?"begin":"ok"));
   }

   /**
   \brief Fails with the last Windows error at the exact diagnostic boundary.
   \details Never substitutes a system Mesa or Vulkan runtime.
   \param svStage Native operation which failed.
   \returns Never returns.
   \throw std::runtime_error Always.
   */
   [[noreturn]] static void Fail(std::string_view const svStage) {
      DWORD const uError=GetLastError();
      throw std::runtime_error {std::format(
         "WGL native probe failed at {} (Win32 error {})",svStage,uError)};
   }

public:
   /**
   \brief Prepares exact Mesa DLLs and resolves the needed WGL entry points.
   \details No SDL video driver is initialized in this probe.
   \param pCallback Flushed diagnostic function.
   \throw std::runtime_error On a missing managed DLL or WGL export.
   */
   explicit NativeWglContextProbe(TraceCallback const pCallback):
      theModules(pCallback),pTrace(pCallback) {
      Trace("exports",true);
      fnCreateContext=reinterpret_cast<CreateContextFn>(
         theModules.GetOpenGLExport("wglCreateContext"));
      fnMakeCurrent=reinterpret_cast<MakeCurrentFn>(
         theModules.GetOpenGLExport("wglMakeCurrent"));
      fnDeleteContext=reinterpret_cast<DeleteContextFn>(
         theModules.GetOpenGLExport("wglDeleteContext"));
      if(!fnCreateContext||!fnMakeCurrent||!fnDeleteContext)
         throw std::runtime_error {"Native WGL context entry points unavailable"};
      Trace("exports",false);
   }

   NativeWglContextProbe(NativeWglContextProbe const&)=delete;
   NativeWglContextProbe& operator=(NativeWglContextProbe const&)=delete;

   /**
   \brief Releases the native WGL context and its hidden window in reverse order.
   \details The preloaded Mesa modules remain alive throughout this cleanup.
   \throw Nothing.
   */
   ~NativeWglContextProbe() noexcept {
      if(hContext && fnMakeCurrent)
         fnMakeCurrent(hDC,nullptr);
      if(hContext && fnDeleteContext)
         fnDeleteContext(hContext);
      if(hDC && hWindow)
         ReleaseDC(hWindow,hDC);
      if(hWindow)
         DestroyWindow(hWindow);
      if(uWindowClass)
         UnregisterClassW(wszWindowClass,hInstance);
   }

   /**
   \brief Exercises real WGL context creation through the managed Zink DLLs.
   \details Matches the native phases behind SDL's temporary extension
      context: hidden window, DC, pixel format, context creation, activation,
      GL renderer query and context cleanup.
   \returns True only after a valid GL renderer and version are obtained.
   \throw std::runtime_error On failed Win32/WGL initialization.
   */
   [[nodiscard]] bool Run() {
      hInstance=GetModuleHandleW(nullptr);
      WNDCLASSW theClass {};
      theClass.style=CS_OWNDC;
      theClass.lpfnWndProc=DefWindowProcW;
      theClass.hInstance=hInstance;
      theClass.lpszClassName=wszWindowClass;

      Trace("RegisterClassW",true);
      uWindowClass=RegisterClassW(&theClass);
      if(!uWindowClass)
         Fail("RegisterClassW");
      Trace("RegisterClassW",false);

      Trace("CreateWindowExW",true);
      hWindow=CreateWindowExW(0,wszWindowClass,L"Mesa WGL native probe",
         WS_POPUP|WS_DISABLED,0,0,16,16,nullptr,nullptr,hInstance,nullptr);
      if(!hWindow)
         Fail("CreateWindowExW");
      Trace("CreateWindowExW",false);

      Trace("GetDC",true);
      hDC=GetDC(hWindow);
      if(!hDC)
         Fail("GetDC");
      Trace("GetDC",false);

      PIXELFORMATDESCRIPTOR thePixelFormat {};
      thePixelFormat.nSize=sizeof(thePixelFormat);
      thePixelFormat.nVersion=1;
      thePixelFormat.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|
         PFD_DOUBLEBUFFER;
      thePixelFormat.iPixelType=PFD_TYPE_RGBA;
      thePixelFormat.cColorBits=24;
      thePixelFormat.cDepthBits=24;
      thePixelFormat.cStencilBits=8;
      thePixelFormat.iLayerType=PFD_MAIN_PLANE;

      Trace("ChoosePixelFormat",true);
      int const iPixelFormat=ChoosePixelFormat(hDC,&thePixelFormat);
      if(iPixelFormat==0)
         Fail("ChoosePixelFormat");
      pTrace(std::format("SHOWCASE|WGL_CONTEXT|pixel-format|index={}",
         iPixelFormat));
      Trace("ChoosePixelFormat",false);

      Trace("SetPixelFormat",true);
      if(!SetPixelFormat(hDC,iPixelFormat,&thePixelFormat))
         Fail("SetPixelFormat");
      Trace("SetPixelFormat",false);

      Trace("wglCreateContext",true);
      hContext=fnCreateContext(hDC);
      if(!hContext)
         Fail("wglCreateContext");
      Trace("wglCreateContext",false);

      Trace("wglMakeCurrent",true);
      if(!fnMakeCurrent(hDC,hContext))
         Fail("wglMakeCurrent");
      Trace("wglMakeCurrent",false);

      Trace("glGetString",true);
      GetStringFn const fnGetString=reinterpret_cast<GetStringFn>(
         theModules.GetOpenGLExport("glGetString"));
      if(!fnGetString)
         throw std::runtime_error {"Managed Mesa GL entry glGetString missing"};
      GLubyte const* const pRenderer=fnGetString(GL_RENDERER);
      GLubyte const* const pVersion=fnGetString(GL_VERSION);
      if(!pRenderer||!pVersion)
         throw std::runtime_error {"Native WGL context returned no GL renderer"};
      pTrace(std::format("SHOWCASE|WGL_CONTEXT|renderer={} version={}",
         reinterpret_cast<char const*>(pRenderer),
         reinterpret_cast<char const*>(pVersion)));
      Trace("glGetString",false);

      // Destruction is performed only after this evidence; a stuck driver
      // cleanup will be identified by the supervisor's last checkpoint.
      return true;
   }
};

/**
\brief Runs the SDL-independent native Mesa WGL verification.
\details The caller must have selected GALLIUM_DRIVER before invoking it.
\param pTrace Synchronous diagnostic callback.
\returns True when an actual WGL OpenGL context reports a renderer.
\throw std::runtime_error On any native setup or driver failure.
*/
[[nodiscard]] inline bool ProbeNativeMesaWgl(
   NativeWglContextProbe::TraceCallback const pTrace) {
   pTrace("SHOWCASE|WGL_CONTEXT|native-probe|begin");
   {
      NativeWglContextProbe theContext(pTrace);
      if(!theContext.Run())
         return false;
      pTrace("SHOWCASE|WGL_CONTEXT|cleanup|begin");
   }
   pTrace("SHOWCASE|WGL_CONTEXT|cleanup|ok");
   return true;
}

} // namespace adecc::graphics
