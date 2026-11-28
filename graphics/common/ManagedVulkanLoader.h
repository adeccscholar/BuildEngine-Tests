#pragma once

#include <windows.h>

#include <array>
#include <filesystem>
#include <format>
#include <stdexcept>
#include <string>

namespace adecc::graphics {

/**
\brief Owns the exact application-local Vulkan Loader DLL.
\details The loader is never resolved through PATH, a Windows SDK, or a
   system Vulkan runtime. A missing file and a failing DLL load are reported
   separately, because Win32 error 126 can also indicate a missing dependency.
\note The caller must release all Vulkan instances before this module unloads.
*/
class ManagedVulkanModule final {
   HMODULE hModule {};

public:
   /**
   \brief Loads the Vulkan Loader staged beside the current executable.
   \details Resolves the executable directory, verifies the required file,
      and permits dependencies only from that directory and Windows System32.
   \throw std::runtime_error If the executable path, loader file, or DLL load
      fails. Failure messages preserve the exact expected path and Win32 code.
   */
   ManagedVulkanModule() {
      std::array<wchar_t,32768> arrExecutable {};
      DWORD const uLength=GetModuleFileNameW(nullptr,arrExecutable.data(),
         static_cast<DWORD>(arrExecutable.size()));
      if(uLength==0 || uLength>=arrExecutable.size())
         throw std::runtime_error {std::format(
            "Cannot locate executable for managed Vulkan Loader (Win32 error {})",
            GetLastError())};

      std::filesystem::path const theLoader=
         std::filesystem::path {std::wstring {arrExecutable.data(),uLength}}
            .parent_path() / L"vulkan-1.dll";
      if(!std::filesystem::is_regular_file(theLoader))
         throw std::runtime_error {std::format(
            "Managed Vulkan Loader not staged beside executable: {}",
            theLoader.string())};

      hModule=LoadLibraryExW(theLoader.c_str(),nullptr,
         LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
      if(!hModule) {
         DWORD const uError=GetLastError();
         throw std::runtime_error {std::format(
            "Managed Vulkan Loader exists at {} but LoadLibraryExW failed "
            "(Win32 error {}); verify the exact BCC64X runtime dependency "
            "closure and loader imports",
            theLoader.string(),uError)};
      }
   }

   ManagedVulkanModule(ManagedVulkanModule const&)=delete;
   ManagedVulkanModule& operator=(ManagedVulkanModule const&)=delete;

   /**
   \brief Releases the loaded module after all caller-owned Vulkan objects.
   \details The owner is scoped to device enumeration or backend preflight.
   \throw Nothing.
   */
   ~ManagedVulkanModule() noexcept {
      if(hModule) FreeLibrary(hModule);
   }

   /**
   \brief Resolves an exported Vulkan function from the managed loader.
   \details No global Vulkan DLL lookup is performed.
   \param szName Null-terminated exact exported function name.
   \returns Export address, or nullptr when absent.
   \throw Nothing.
   */
   [[nodiscard]] FARPROC Proc(char const* const szName) const noexcept {
      return GetProcAddress(hModule,szName);
   }
};

} // namespace adecc::graphics
