#pragma once

#include "VulkanDeviceEvidence.h"

#include <cstdint>
#include <format>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace adecc::graphics {

/**
\brief Verifies a real Vulkan logical device without SDL or Mesa Zink.
\details Uses only the exact application-local Vulkan loader, Vulkan 1.0 core
   entrypoints, one graphics queue and no optional features or extensions.
   This differentiates ICD vkCreateDevice failures from later Mesa Zink
   initialization. The CLI runs this function in its supervised child process.
\note Successful device creation is necessary, but not sufficient, for Zink.
*/
class VulkanLogicalDeviceProbe final {
public:
   using TraceCallback=void (*)(std::string_view);

private:
   TraceCallback pTrace;

   /**
   \brief Writes a completed, flushed Vulkan step to the CLI diagnostics.
   \details Output includes the selected physical GPU and Vulkan result code.
   \param svStage Native Vulkan entrypoint or checkpoint.
   \param svState Either begin or ok.
   \returns Nothing.
   \throw Nothing intentionally from the caller's diagnostic callback.
   */
   void Trace(std::string_view const svStage,
      std::string_view const svState) const {
      pTrace(std::format("SHOWCASE|VK_DEVICE|{}|{}",svStage,svState));
   }

   /**
   \brief Converts a Vulkan error into a bounded test failure.
   \details Every failure reports the actual VkResult.
   \param svCall Failing Vulkan function.
   \param eResult Vulkan result code.
   \returns Never returns.
   \throw std::runtime_error Always.
   */
   [[noreturn]] static void Fail(std::string_view const svCall,
      VkResult const eResult) {
      throw std::runtime_error {std::format(
         "{} returned VkResult {}",svCall,static_cast<int>(eResult))};
   }

public:
   /**
   \brief Creates one physical-device-specific Vulkan logical device.
   \details Vendor IDs refer to the enumerated native Intel/NVIDIA ICD.
      This function cannot implicitly choose a different adapter on failure.
   \param pCallback Diagnostic callback writing synchronously to file and CLI.
   \returns Nothing.
   \throw std::invalid_argument If the callback is null.
   */
   explicit VulkanLogicalDeviceProbe(TraceCallback const pCallback):
      pTrace(pCallback) {
      if(!pTrace)
         throw std::invalid_argument {"Vulkan device probe needs a diagnostic callback"};
   }

   /**
   \brief Performs Vulkan instance, device and graphics-queue initialization.
   \details Each physical GPU is tested independently, under the existing
      process supervisor. Device and instance are released in reverse order.
   \param svVendor Exact vendor selection: intel or nvidia.
   \returns True if the Vulkan driver created a real graphics-queue device.
   \throw std::runtime_error On Vulkan loader, ICD or queue failure.
   \throw std::invalid_argument For unknown vendor selection.
   */
   [[nodiscard]] bool Run(std::string_view const svVendor) const {
      std::uint32_t uRequestedVendor {};
      if(svVendor=="intel")
         uRequestedVendor=0x8086U;
      else if(svVendor=="nvidia")
         uRequestedVendor=0x10DEU;
      else
         throw std::invalid_argument {
            "Vulkan logical device probe expects intel or nvidia"};

      Trace("loader","begin");
      ManagedVulkanModule const theModule;
      auto const fnGetProcAddr=reinterpret_cast<PFN_vkGetInstanceProcAddr>(
         theModule.Proc("vkGetInstanceProcAddr"));
      if(!fnGetProcAddr)
         throw std::runtime_error {"Vulkan Loader entrypoint missing"};
      Trace("loader","ok");

      auto const fnCreateInstance=reinterpret_cast<PFN_vkCreateInstance>(
         fnGetProcAddr(VK_NULL_HANDLE,"vkCreateInstance"));
      if(!fnCreateInstance)
         throw std::runtime_error {"vkCreateInstance entrypoint missing"};
      VkApplicationInfo const theApplication {
         .sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,
         .pApplicationName="BuildEngine Vulkan Logical Device Probe",
         .applicationVersion=VK_MAKE_API_VERSION(0,1,0,0),
         .pEngineName="BuildEngine",
         .engineVersion=VK_MAKE_API_VERSION(0,1,0,0),
         .apiVersion=VK_API_VERSION_1_0
      };
      VkInstanceCreateInfo const theInstanceInfo {
         .sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
         .pApplicationInfo=&theApplication
      };
      VkInstance theInstance {VK_NULL_HANDLE};
      Trace("vkCreateInstance","begin");
      VkResult const eInstance=fnCreateInstance(
         &theInstanceInfo,nullptr,&theInstance);
      if(eInstance!=VK_SUCCESS||theInstance==VK_NULL_HANDLE)
         Fail("vkCreateInstance",eInstance);
      Trace("vkCreateInstance","ok");

      auto const fnDestroyInstance=reinterpret_cast<PFN_vkDestroyInstance>(
         fnGetProcAddr(theInstance,"vkDestroyInstance"));
      if(!fnDestroyInstance)
         throw std::runtime_error {"vkDestroyInstance entrypoint missing"};
      struct InstanceGuard final {
         VkInstance theInstance;
         PFN_vkDestroyInstance fnDestroy;
         ~InstanceGuard() noexcept {
            fnDestroy(theInstance,nullptr);
         }
      } theInstanceGuard {theInstance,fnDestroyInstance};

      auto const fnEnumerate=reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(
         fnGetProcAddr(theInstance,"vkEnumeratePhysicalDevices"));
      auto const fnProperties=reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(
         fnGetProcAddr(theInstance,"vkGetPhysicalDeviceProperties"));
      auto const fnQueueFamilies=
         reinterpret_cast<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(
            fnGetProcAddr(theInstance,"vkGetPhysicalDeviceQueueFamilyProperties"));
      auto const fnCreateDevice=reinterpret_cast<PFN_vkCreateDevice>(
         fnGetProcAddr(theInstance,"vkCreateDevice"));
      auto const fnGetDeviceProcAddr=reinterpret_cast<PFN_vkGetDeviceProcAddr>(
         fnGetProcAddr(theInstance,"vkGetDeviceProcAddr"));
      if(!fnEnumerate||!fnProperties||!fnQueueFamilies||
         !fnCreateDevice||!fnGetDeviceProcAddr)
         throw std::runtime_error {"Vulkan ICD core entrypoints missing"};

      std::uint32_t uCount {};
      Trace("vkEnumeratePhysicalDevices","begin");
      VkResult eEnumerate=fnEnumerate(theInstance,&uCount,nullptr);
      if(eEnumerate!=VK_SUCCESS)
         Fail("vkEnumeratePhysicalDevices(count)",eEnumerate);
      if(!uCount)
         throw std::runtime_error {"No Vulkan physical devices"};
      std::vector<VkPhysicalDevice> vecDevices(uCount);
      eEnumerate=fnEnumerate(theInstance,&uCount,vecDevices.data());
      if(eEnumerate!=VK_SUCCESS)
         Fail("vkEnumeratePhysicalDevices(list)",eEnumerate);
      vecDevices.resize(uCount);
      Trace("vkEnumeratePhysicalDevices","ok");

      VkPhysicalDevice theSelected {VK_NULL_HANDLE};
      VkPhysicalDeviceProperties theSelectedProperties {};
      for(VkPhysicalDevice const thePhysical : vecDevices) {
         VkPhysicalDeviceProperties theProperties {};
         fnProperties(thePhysical,&theProperties);
         pTrace(std::format(
            "SHOWCASE|VK_DEVICE|candidate|name={} vendor=0x{:04X} device=0x{:04X}",
            theProperties.deviceName,theProperties.vendorID,theProperties.deviceID));
         if(!theSelected && theProperties.vendorID==uRequestedVendor &&
            (theProperties.deviceType==VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ||
             theProperties.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)) {
            theSelected=thePhysical;
            theSelectedProperties=theProperties;
         }
      }
      if(!theSelected)
         throw std::runtime_error {std::format(
            "No hardware Vulkan device found for vendor=0x{:04X}",
            uRequestedVendor)};
      pTrace(std::format(
         "SHOWCASE|VK_DEVICE|selected|name={} vendor=0x{:04X} device=0x{:04X}",
         theSelectedProperties.deviceName,theSelectedProperties.vendorID,
         theSelectedProperties.deviceID));

      Trace("vkGetPhysicalDeviceQueueFamilyProperties","begin");
      std::uint32_t uQueueFamilyCount {};
      fnQueueFamilies(theSelected,&uQueueFamilyCount,nullptr);
      if(!uQueueFamilyCount)
         throw std::runtime_error {"Selected Vulkan ICD has no queue families"};
      std::vector<VkQueueFamilyProperties> vecFamilies(uQueueFamilyCount);
      fnQueueFamilies(theSelected,&uQueueFamilyCount,vecFamilies.data());
      vecFamilies.resize(uQueueFamilyCount);
      std::uint32_t uGraphicsFamily=UINT32_MAX;
      for(std::uint32_t uIndex=0;uIndex<uQueueFamilyCount;++uIndex) {
         if(vecFamilies[uIndex].queueCount>0 &&
            (vecFamilies[uIndex].queueFlags&VK_QUEUE_GRAPHICS_BIT)) {
            uGraphicsFamily=uIndex;
            break;
         }
      }
      if(uGraphicsFamily==UINT32_MAX)
         throw std::runtime_error {"Selected Vulkan ICD has no graphics queue"};
      pTrace(std::format("SHOWCASE|VK_DEVICE|graphics-queue-family|index={}",
         uGraphicsFamily));
      Trace("vkGetPhysicalDeviceQueueFamilyProperties","ok");

      float const flQueuePriority=1.0F;
      VkDeviceQueueCreateInfo const theQueueInfo {
         .sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
         .queueFamilyIndex=uGraphicsFamily,
         .queueCount=1U,
         .pQueuePriorities=&flQueuePriority
      };
      VkDeviceCreateInfo const theDeviceInfo {
         .sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
         .queueCreateInfoCount=1U,
         .pQueueCreateInfos=&theQueueInfo
      };
      VkDevice theDevice {VK_NULL_HANDLE};
      Trace("vkCreateDevice","begin");
      VkResult const eDevice=fnCreateDevice(theSelected,&theDeviceInfo,
         nullptr,&theDevice);
      if(eDevice!=VK_SUCCESS||theDevice==VK_NULL_HANDLE)
         Fail("vkCreateDevice",eDevice);
      Trace("vkCreateDevice","ok");

      auto const fnDestroyDevice=reinterpret_cast<PFN_vkDestroyDevice>(
         fnGetDeviceProcAddr(theDevice,"vkDestroyDevice"));
      if(!fnDestroyDevice)
         throw std::runtime_error {"vkDestroyDevice entrypoint missing"};
      struct DeviceGuard final {
         VkDevice theDevice;
         PFN_vkDestroyDevice fnDestroy;
         ~DeviceGuard() noexcept {
            fnDestroy(theDevice,nullptr);
         }
      } theDeviceGuard {theDevice,fnDestroyDevice};

      auto const fnGetQueue=reinterpret_cast<PFN_vkGetDeviceQueue>(
         fnGetDeviceProcAddr(theDevice,"vkGetDeviceQueue"));
      if(!fnGetQueue)
         throw std::runtime_error {"vkGetDeviceQueue entrypoint missing"};
      VkQueue theQueue {VK_NULL_HANDLE};
      Trace("vkGetDeviceQueue","begin");
      fnGetQueue(theDevice,uGraphicsFamily,0,&theQueue);
      if(theQueue==VK_NULL_HANDLE)
         throw std::runtime_error {"Vulkan graphics queue unavailable"};
      Trace("vkGetDeviceQueue","ok");

      // Destructors will invoke native Vulkan driver cleanup. A hang during
      // cleanup is bounded by the supervising CLI process.
      Trace("vkDestroyDevice-and-Instance","begin");
      return true;
   }
};

/**
\brief Runs a vendor-specific, driver-independent logical Vulkan device probe.
\details The native CLI supervisor isolates potential hangs per invocation.
\param svVendor Intel or NVIDIA vendor selection.
\param pTrace Synchronous diagnostic output callback.
\returns True when graphics queue creation succeeded.
\throw std::exception On native Vulkan error.
*/
[[nodiscard]] inline bool ProbeManagedVulkanLogicalDevice(
   std::string_view const svVendor,
   VulkanLogicalDeviceProbe::TraceCallback const pTrace) {
   VulkanLogicalDeviceProbe const theProbe {pTrace};
   bool const bPassed=theProbe.Run(svVendor);
   pTrace("SHOWCASE|VK_DEVICE|vkDestroyDevice-and-Instance|ok");
   return bPassed;
}

} // namespace adecc::graphics
