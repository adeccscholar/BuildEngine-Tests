#pragma once

#include <windows.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <format>
#include <print>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace adecc::graphics {

/**
\brief Describes an actual physical device enumerated by the managed Vulkan Loader.
\details Device identity comes from the loaded Vulkan ICD, not an OpenGL backend request.
*/
struct VulkanDeviceEvidence final {
   std::string strName;
   std::uint32_t uVendorId {};
   std::uint32_t uDeviceId {};
   std::uint32_t uApiVersion {};
   VkPhysicalDeviceType theType {VK_PHYSICAL_DEVICE_TYPE_OTHER};

   /**
   \brief Classifies a physical Vulkan adapter without accepting CPU rasterizers.
   \details Integrated and discrete devices are physical GPU evidence.
   \returns True for a hardware GPU.
   \throw Nothing.
   */
   [[nodiscard]] bool IsHardware() const noexcept {
      return theType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ||
         theType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
   }
};

/**
\brief Enumerates Vulkan devices through the BuildEngine-staged application DLL.
\details Does not load Vulkan from PATH, a system SDK or an unrelated package.
   All API functions are resolved from the pinned loader through
   vkGetInstanceProcAddr, avoiding a second static Vulkan link dependency.
\returns Physical devices reported by the actual installed Vulkan ICD.
\throw std::runtime_error On missing loader exports, Vulkan errors or no ICD devices.
*/
[[nodiscard]] inline std::vector<VulkanDeviceEvidence> EnumerateManagedVulkanDevices() {
   struct ModuleGuard final {
      HMODULE hModule {LoadLibraryExW(
         L"vulkan-1.dll",nullptr,LOAD_LIBRARY_SEARCH_APPLICATION_DIR)};
      ~ModuleGuard() { if(hModule) FreeLibrary(hModule); }
   } theModule;
   if(!theModule.hModule)
      throw std::runtime_error {std::format(
         "Managed Vulkan loader not staged (Win32 error {})",GetLastError())};

   auto const fnGetProcAddr=reinterpret_cast<PFN_vkGetInstanceProcAddr>(
      GetProcAddress(theModule.hModule,"vkGetInstanceProcAddr"));
   if(!fnGetProcAddr)
      throw std::runtime_error {"Managed Vulkan loader has no vkGetInstanceProcAddr"};

   auto const fnCreate=reinterpret_cast<PFN_vkCreateInstance>(
      fnGetProcAddr(VK_NULL_HANDLE,"vkCreateInstance"));
   if(!fnCreate)
      throw std::runtime_error {"Managed Vulkan loader has no vkCreateInstance"};

   VkApplicationInfo const theAppInfo {
      .sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,
      .pApplicationName="BuildEngine Vulkan Device Evidence",
      .applicationVersion=VK_MAKE_API_VERSION(0,1,0,0),
      .pEngineName="BuildEngine",
      .engineVersion=VK_MAKE_API_VERSION(0,1,0,0),
      .apiVersion=VK_API_VERSION_1_0
   };
   VkInstanceCreateInfo const theCreateInfo {
      .sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .pApplicationInfo=&theAppInfo
   };

   VkInstance theInstance {VK_NULL_HANDLE};
   VkResult const eCreate=fnCreate(&theCreateInfo,nullptr,&theInstance);
   if(eCreate!=VK_SUCCESS || theInstance==VK_NULL_HANDLE)
      throw std::runtime_error {std::format(
         "Vulkan vkCreateInstance failed (VkResult {})",static_cast<int>(eCreate))};

   auto const fnDestroy=reinterpret_cast<PFN_vkDestroyInstance>(
      fnGetProcAddr(theInstance,"vkDestroyInstance"));
   if(!fnDestroy)
      throw std::runtime_error {"Vulkan instance has no vkDestroyInstance"};

   struct InstanceGuard final {
      VkInstance theInstance;
      PFN_vkDestroyInstance fnDestroy;
      ~InstanceGuard() { fnDestroy(theInstance,nullptr); }
   } theGuard {theInstance,fnDestroy};

   auto const fnEnumerate=reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(
      fnGetProcAddr(theInstance,"vkEnumeratePhysicalDevices"));
   auto const fnProperties=reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(
      fnGetProcAddr(theInstance,"vkGetPhysicalDeviceProperties"));
   if(!fnEnumerate || !fnProperties)
      throw std::runtime_error {"Vulkan ICD device enumeration functions unavailable"};

   std::uint32_t uCount {};
   VkResult eResult=fnEnumerate(theInstance,&uCount,nullptr);
   if(eResult!=VK_SUCCESS)
      throw std::runtime_error {std::format(
         "Vulkan device count failed (VkResult {})",static_cast<int>(eResult))};
   if(uCount==0)
      throw std::runtime_error {"Vulkan Loader found no physical devices"};

   std::vector<VkPhysicalDevice> vecHandles(uCount);
   eResult=fnEnumerate(theInstance,&uCount,vecHandles.data());
   if(eResult!=VK_SUCCESS && eResult!=VK_INCOMPLETE)
      throw std::runtime_error {std::format(
         "Vulkan device enumeration failed (VkResult {})",static_cast<int>(eResult))};
   if(eResult==VK_INCOMPLETE)
      throw std::runtime_error {"Vulkan physical device list changed during enumeration"};

   vecHandles.resize(uCount);
   std::vector<VulkanDeviceEvidence> vecDevices;
   vecDevices.reserve(vecHandles.size());
   for(VkPhysicalDevice const theDevice : vecHandles) {
      VkPhysicalDeviceProperties theProperties {};
      fnProperties(theDevice,&theProperties);
      vecDevices.push_back(VulkanDeviceEvidence {
         .strName=theProperties.deviceName,
         .uVendorId=theProperties.vendorID,
         .uDeviceId=theProperties.deviceID,
         .uApiVersion=theProperties.apiVersion,
         .theType=theProperties.deviceType
      });
   }
   return vecDevices;
}

/**
\brief Checks whether the Zink OpenGL renderer names an enumerated Vulkan GPU.
\details Exact normalized substring matching is deliberately conservative:
   merely finding a GPU elsewhere in the system does not prove Zink used it.
\param svRenderer Actual GL_RENDERER string from the live OpenGL context.
\param vecDevices Vulkan ICD device enumeration result.
\returns True when a reported physical GPU name appears in the Zink renderer.
\throw Nothing intentionally.
*/
[[nodiscard]] inline bool VulkanRendererMatchesDevice(std::string_view const svRenderer,
   std::vector<VulkanDeviceEvidence> const& vecDevices) {
   auto ToLower=[](std::string_view const svValue)->std::string {
      std::string strValue {svValue};
      std::ranges::transform(strValue,strValue.begin(),
         [](unsigned char const uChar)->char {
            return static_cast<char>(std::tolower(uChar));
         });
      return strValue;
   };
   std::string const strRenderer=ToLower(svRenderer);
   for(VulkanDeviceEvidence const& theDevice : vecDevices)
      if(theDevice.IsHardware() && !theDevice.strName.empty() &&
         strRenderer.find(ToLower(theDevice.strName))!=std::string::npos)
         return true;
   return false;
}

/**
\brief Emits machine-readable Vulkan ICD and adapter evidence.
\details Names, IDs and types originate from Vulkan instance enumeration.
\param vecDevices Vulkan physical devices.
\returns Nothing.
\throw std::format_error If diagnostic formatting fails.
*/
inline void ReportVulkanDevices(std::vector<VulkanDeviceEvidence> const& vecDevices) {
   for(std::size_t uIndex=0;uIndex<vecDevices.size();++uIndex) {
      VulkanDeviceEvidence const& theDevice=vecDevices[uIndex];
      std::println(
         "SHOWCASE|VULKAN|DEVICE|index={} name={} vendor=0x{:04X} device=0x{:04X} "
         "type={} api={}.{}.{} hardware={}",
         uIndex,theDevice.strName,theDevice.uVendorId,theDevice.uDeviceId,
         static_cast<int>(theDevice.theType),
         VK_API_VERSION_MAJOR(theDevice.uApiVersion),
         VK_API_VERSION_MINOR(theDevice.uApiVersion),
         VK_API_VERSION_PATCH(theDevice.uApiVersion),
         theDevice.IsHardware()?"true":"false");
   }
}

} // namespace adecc::graphics
