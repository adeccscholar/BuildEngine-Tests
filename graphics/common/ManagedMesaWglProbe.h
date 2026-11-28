#pragma once

#include "ManagedVulkanLoader.h"

#include <windows.h>

#include <array>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>

namespace adecc::graphics {

/**
\brief Traces application-local Mesa WGL module loading before SDL starts.
\details Discriminates blocked native DLL loading from blocked WGL export
   resolution. Modules remain loaded until after the SDL OpenGL context is
   destroyed. All paths are resolved strictly beside the executable, never via
   PATH, the Windows SDK, or another Mesa package revision.
\note The existing caller-side process supervisor bounds a blocked Win32 loader.
*/
class ManagedMesaWglProbe final {
   using TraceCallback=void (*)(std::string_view);

   /**
   \brief Retains a native module while another module or SDL uses it.
   \details Releases the module only after subsequent WGL consumers exit.
   */
   class Module final {
      HMODULE hModule {};
   public:
      Module(Module const&)=delete;
      Module& operator=(Module const&)=delete;
      Module()=default;
      ~Module() noexcept {
         if(hModule)
            FreeLibrary(hModule);
      }

      /**
      \brief Loads a single verified, application-local native DLL.
      \details Each potentially blocking loader call is traced before entry.
      \param thePath Absolute source DLL path.
      \param svName Diagnostic component name.
      \param pTrace Trace callback writing synchronously to file and stderr.
      \returns Nothing.
      \throw std::runtime_error If the DLL is absent or cannot be loaded.
      */
      void Load(std::filesystem::path const& thePath,
         std::string_view const svName,TraceCallback const pTrace) {
         if(!std::filesystem::is_regular_file(thePath))
            throw std::runtime_error {std::format(
               "Managed Mesa DLL not staged: {}",thePath.string())};
         pTrace(std::format("SHOWCASE|WGL_DLL|{}|LoadLibraryExW|begin|{}",
            svName,thePath.string()));
         hModule=LoadLibraryExW(thePath.c_str(),nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
            LOAD_LIBRARY_SEARCH_APPLICATION_DIR |
            LOAD_LIBRARY_SEARCH_SYSTEM32);
         if(!hModule)
            throw std::runtime_error {std::format(
               "Managed Mesa DLL {} failed to load at {} (Win32 error {})",
               svName,thePath.string(),GetLastError())};
         pTrace(std::format("SHOWCASE|WGL_DLL|{}|LoadLibraryExW|ok",svName));
      }

      /**
      \brief Traces resolving one exported Win32 WGL function.
      \details GetProcAddress may resolve forwarded exports and is a separate
         diagnostic boundary from loading the module itself.
      \param szExport Null-terminated export name.
      \param pTrace Trace callback.
      \returns Nothing.
      \throw std::runtime_error If the export does not exist.
      */
      void VerifyExport(char const* const szExport,
         TraceCallback const pTrace) const {
         pTrace(std::format("SHOWCASE|WGL_EXPORT|{}|begin",szExport));
         FARPROC const pProc=GetProcAddress(hModule,szExport);
         if(!pProc)
            throw std::runtime_error {std::format(
               "Managed Mesa WGL export {} unavailable (Win32 error {})",
               szExport,GetLastError())};
         pTrace(std::format("SHOWCASE|WGL_EXPORT|{}|ok",szExport));
      }
      /**
      \brief Resolves an already loaded module's exported function.
      \details Does not alter module load state or reference counts.
      \param szExport Null-terminated symbol name.
      \returns Win32 export address or nullptr.
      \throw Nothing.
      */
      [[nodiscard]] FARPROC Proc(char const* const szExport) const noexcept {
         return hModule?GetProcAddress(hModule,szExport):nullptr;
      }
   };

   ManagedVulkanModule theVulkan;
   Module theGallium;
   Module theOpenGL;
   std::filesystem::path theOpenGLPath;

public:
   /**
   \brief Preloads the pinned Vulkan runtime and the WGL runtime pair.
   \details Gallium and OpenGL modules are loaded independently with exact
      absolute paths before the SDL loading routine. SDL subsequently opens
      the same application-local OpenGL DLL rather than a package-root copy.
   \param pTrace Synchronous diagnostic callback.
   \throw std::runtime_error On a missing DLL or failed WGL export.
   */
   explicit ManagedMesaWglProbe(TraceCallback const pTrace) {
      std::array<wchar_t,32768> arrExecutable {};
      DWORD const uLength=GetModuleFileNameW(nullptr,arrExecutable.data(),
         static_cast<DWORD>(arrExecutable.size()));
      if(!uLength || uLength>=arrExecutable.size())
         throw std::runtime_error {"Cannot locate executable for Mesa WGL probe"};
      std::filesystem::path const theDirectory=
         std::filesystem::path {std::wstring {arrExecutable.data(),uLength}}
            .parent_path();
      theOpenGLPath=theDirectory/L"opengl32.dll";
      pTrace("SHOWCASE|WGL_DLL|vulkan-1.dll|managed|ok");
      theGallium.Load(theDirectory/L"libgallium_wgl.dll",
         "libgallium_wgl.dll",pTrace);
      theOpenGL.Load(theOpenGLPath,"opengl32.dll",pTrace);

      for(char const* const szExport : {
         "wglGetProcAddress","wglCreateContext","wglDeleteContext",
         "wglMakeCurrent","wglShareLists","wglSwapBuffers",
         "wglDescribePixelFormat","wglChoosePixelFormat",
         "wglGetPixelFormat","wglSetPixelFormat"})
         theOpenGL.VerifyExport(szExport,pTrace);
      pTrace("SHOWCASE|WGL_DLL|native-preflight|PASS");
   }

   /**
   \brief Gets an export of the verified exact application-local Mesa DLL.
   \details Used by the diagnostic native WGL-context probe to avoid loading
      any different DLL instance through the process module-name table.
   \param szExport Null-terminated exported symbol name.
   \returns Native export address or nullptr when unavailable.
   \throw Nothing.
   */
   [[nodiscard]] FARPROC GetOpenGLExport(char const* const szExport) const noexcept {
      return theOpenGL.Proc(szExport);
   }

   ManagedMesaWglProbe(ManagedMesaWglProbe const&)=delete;
   ManagedMesaWglProbe& operator=(ManagedMesaWglProbe const&)=delete;

   /**
   \brief Returns the exact locally staged OpenGL DLL path for SDL2.
   \details The returned UTF-8 path names the already validated OpenGL DLL.
   \returns UTF-8 path suitable for SDL_GL_LoadLibrary.
   \throw std::bad_alloc If allocation fails.
   */
   [[nodiscard]] std::string OpenGLPathUTF8() const {
      std::u8string const strUtf8=theOpenGLPath.u8string();
      return std::string {strUtf8.begin(),strUtf8.end()};
   }
};

} // namespace adecc::graphics
