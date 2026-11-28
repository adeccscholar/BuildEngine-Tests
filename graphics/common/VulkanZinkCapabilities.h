#pragma once

#include "VulkanDeviceEvidence.h"

#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace adecc::graphics {

/**
\brief Inspects the real Vulkan capabilities needed by Mesa Zink 26.2.1.
\details Only queries physical devices through our managed Vulkan Loader.
   No Mesa GL context, WGL call, Vulkan logical device, shader or GPU work
   is performed. A missing feature is a diagnostic UNSUPPORTED result, never
   a build requirement. Profiles follow mesa-26.2.1/docs/drivers/zink.rst;
   the vendor's exact Vulkan capability data is always retained.
\note This probe is a diagnostic subset of Mesa's original
   VP_ZINK_requirements.json and cannot replace the complete upstream checker.
*/
class VulkanZinkCapabilities final {
public:
   using TraceCallback=void (*)(std::string_view);

private:
   TraceCallback pTrace;

   /**
   \brief Reports one supported or unsupported capability.
   \details Uses real Vulkan properties, feature bits or extension inventory.
   \param svProfile OpenGL level or diagnostic category.
   \param svKind feature, extension, format or limit.
   \param svName Exact capability identifier.
   \param bSupported Whether Vulkan reported the required capability.
   \param uMissing Accumulated number of unmet requirements.
   \returns Nothing.
   \throw std::format_error If diagnostic formatting fails.
   */
   void Requirement(std::string_view const svProfile,
      std::string_view const svKind,std::string_view const svName,
      bool const bSupported,std::size_t& uMissing) const {
      if(!bSupported) ++uMissing;
      pTrace(std::format("SHOWCASE|ZINK_CAPS|{}|{}|{}|{}",
         svProfile,svKind,svName,
         bSupported?"SUPPORTED":"UNSUPPORTED"));
   }

public:
   /**
   \brief Creates a host-independent diagnostic object.
   \details The callback writes checkpoints to the supervised CLI log.
   \param fnTrace Mandatory diagnostic logger.
   \throw std::invalid_argument If fnTrace is null.
   */
   explicit VulkanZinkCapabilities(TraceCallback const fnTrace):
      pTrace(fnTrace) {
      if(!pTrace)
         throw std::invalid_argument {
            "Vulkan Zink capabilities probe needs a diagnostic callback"};
   }

   /**
   \brief Probes a vendor's Vulkan physical-device features and extensions.
   \details Missing hardware is UNAVAILABLE; missing requirements are
      UNSUPPORTED. Neither is a BuildEngine compilation or install failure.
      All Vulkan instance operations run in a supervised CLI child process.
      No graphics hardware is accessed during the BuildEngine package build.
   \param svVendor intel or nvidia.
   \returns True when the capability inventory finished, including an
      UNAVAILABLE or UNSUPPORTED diagnostic outcome.
   \throw std::invalid_argument On an unsupported vendor token.
   \throw std::runtime_error On Vulkan loader or ICD API execution errors.
   */
   [[nodiscard]] bool Run(std::string_view const svVendor) const {
      std::uint32_t uWantedVendor {};
      if(svVendor=="intel") uWantedVendor=0x8086U;
      else if(svVendor=="nvidia") uWantedVendor=0x10DEU;
      else throw std::invalid_argument {
         "Vulkan capabilities vendor must be intel or nvidia"};

      pTrace(std::format(
         "SHOWCASE|ZINK_CAPS|START|vendor={}|mesa=26.2.1",svVendor));
      ManagedVulkanModule const theLoader;
      auto const fnProc=reinterpret_cast<PFN_vkGetInstanceProcAddr>(
         theLoader.Proc("vkGetInstanceProcAddr"));
      if(!fnProc)
         throw std::runtime_error {
            "Managed Vulkan Loader has no vkGetInstanceProcAddr"};

      auto const fnCreate=reinterpret_cast<PFN_vkCreateInstance>(
         fnProc(VK_NULL_HANDLE,"vkCreateInstance"));
      if(!fnCreate)
         throw std::runtime_error {"Vulkan vkCreateInstance unavailable"};
      VkApplicationInfo const theApplication {
         .sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,
         .pApplicationName="BuildEngine Zink Capability Diagnostics",
         .applicationVersion=VK_MAKE_API_VERSION(0,1,0,0),
         .pEngineName="BuildEngine",
         .engineVersion=VK_MAKE_API_VERSION(0,1,0,0),
         .apiVersion=VK_API_VERSION_1_1
      };
      VkInstanceCreateInfo const theCreateInfo {
         .sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
         .pApplicationInfo=&theApplication
      };
      VkInstance theInstance {VK_NULL_HANDLE};
      pTrace("SHOWCASE|ZINK_CAPS|vkCreateInstance|begin");
      VkResult const eCreate=fnCreate(&theCreateInfo,nullptr,&theInstance);
      if(eCreate!=VK_SUCCESS||!theInstance)
         throw std::runtime_error {std::format(
            "Vulkan instance creation returned {}",static_cast<int>(eCreate))};
      pTrace("SHOWCASE|ZINK_CAPS|vkCreateInstance|ok");

      auto const fnDestroy=reinterpret_cast<PFN_vkDestroyInstance>(
         fnProc(theInstance,"vkDestroyInstance"));
      if(!fnDestroy)
         throw std::runtime_error {"Vulkan vkDestroyInstance unavailable"};
      struct InstanceGuard final {
         VkInstance theInstance;
         PFN_vkDestroyInstance fnDestroy;
         ~InstanceGuard() noexcept { fnDestroy(theInstance,nullptr); }
      } const theGuard {theInstance,fnDestroy};

      auto const fnEnumerate=reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(
         fnProc(theInstance,"vkEnumeratePhysicalDevices"));
      auto const fnProperties=reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(
         fnProc(theInstance,"vkGetPhysicalDeviceProperties"));
      auto const fnFeatures=reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures>(
         fnProc(theInstance,"vkGetPhysicalDeviceFeatures"));
      auto const fnExtensions=
         reinterpret_cast<PFN_vkEnumerateDeviceExtensionProperties>(
            fnProc(theInstance,"vkEnumerateDeviceExtensionProperties"));
      auto const fnFormat=reinterpret_cast<PFN_vkGetPhysicalDeviceFormatProperties>(
         fnProc(theInstance,"vkGetPhysicalDeviceFormatProperties"));
      auto const fnFeatures2=reinterpret_cast<PFN_vkGetPhysicalDeviceFeatures2>(
         fnProc(theInstance,"vkGetPhysicalDeviceFeatures2"));
      if(!fnEnumerate||!fnProperties||!fnFeatures||!fnExtensions||!fnFormat)
         throw std::runtime_error {
            "Vulkan physical device query functions unavailable"};

      std::uint32_t uCount {};
      pTrace("SHOWCASE|ZINK_CAPS|vkEnumeratePhysicalDevices|begin");
      VkResult eResult=fnEnumerate(theInstance,&uCount,nullptr);
      if(eResult!=VK_SUCCESS)
         throw std::runtime_error {std::format(
            "vkEnumeratePhysicalDevices(count) returned {}",
            static_cast<int>(eResult))};
      if(!uCount) {
         pTrace(std::format(
            "SHOWCASE|ZINK_CAPS|RESULT|UNAVAILABLE|vendor={}|reason=no_devices",
            svVendor));
         return true;
      }
      std::vector<VkPhysicalDevice> vecDevices(uCount);
      eResult=fnEnumerate(theInstance,&uCount,vecDevices.data());
      if(eResult!=VK_SUCCESS)
         throw std::runtime_error {std::format(
            "vkEnumeratePhysicalDevices(list) returned {}",
            static_cast<int>(eResult))};
      vecDevices.resize(uCount);
      pTrace("SHOWCASE|ZINK_CAPS|vkEnumeratePhysicalDevices|ok");

      VkPhysicalDevice theDevice {VK_NULL_HANDLE};
      VkPhysicalDeviceProperties theProperties {};
      for(VkPhysicalDevice const theCandidate:vecDevices) {
         VkPhysicalDeviceProperties theCandidateProperties {};
         fnProperties(theCandidate,&theCandidateProperties);
         pTrace(std::format(
            "SHOWCASE|ZINK_CAPS|CANDIDATE|name={}|vendor=0x{:04X}|device=0x{:04X}",
            theCandidateProperties.deviceName,theCandidateProperties.vendorID,
            theCandidateProperties.deviceID));
         if(!theDevice && theCandidateProperties.vendorID==uWantedVendor &&
            (theCandidateProperties.deviceType==
               VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ||
             theCandidateProperties.deviceType==
               VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU)) {
            theDevice=theCandidate;
            theProperties=theCandidateProperties;
         }
      }
      if(!theDevice) {
         pTrace(std::format(
            "SHOWCASE|ZINK_CAPS|RESULT|UNAVAILABLE|vendor={}|reason=no_matching_gpu",
            svVendor));
         return true;
      }
      pTrace(std::format(
         "SHOWCASE|ZINK_CAPS|SELECTED|name={}|vendor=0x{:04X}|device=0x{:04X}|"
         "api={}.{}.{}",
         theProperties.deviceName,theProperties.vendorID,
         theProperties.deviceID,
         VK_API_VERSION_MAJOR(theProperties.apiVersion),
         VK_API_VERSION_MINOR(theProperties.apiVersion),
         VK_API_VERSION_PATCH(theProperties.apiVersion)));

      std::uint32_t uExtensionCount {};
      pTrace("SHOWCASE|ZINK_CAPS|vkEnumerateDeviceExtensionProperties|begin");
      eResult=fnExtensions(theDevice,nullptr,&uExtensionCount,nullptr);
      if(eResult!=VK_SUCCESS)
         throw std::runtime_error {std::format(
            "vkEnumerateDeviceExtensionProperties(count) returned {}",
            static_cast<int>(eResult))};
      std::vector<VkExtensionProperties> vecExtensions(uExtensionCount);
      if(uExtensionCount) {
         eResult=fnExtensions(theDevice,nullptr,&uExtensionCount,
            vecExtensions.data());
         if(eResult!=VK_SUCCESS)
            throw std::runtime_error {std::format(
               "vkEnumerateDeviceExtensionProperties(list) returned {}",
               static_cast<int>(eResult))};
         vecExtensions.resize(uExtensionCount);
      }
      pTrace(std::format(
         "SHOWCASE|ZINK_CAPS|EXTENSION_INVENTORY|count={}",
         vecExtensions.size()));
      for(VkExtensionProperties const& theExtension:vecExtensions)
         pTrace(std::format(
            "SHOWCASE|ZINK_CAPS|AVAILABLE_EXTENSION|name={}|spec={}",
            theExtension.extensionName,theExtension.specVersion));
      auto const HasExtension=[&vecExtensions](
         std::string_view const svName)->bool {
         for(VkExtensionProperties const& theExtension:vecExtensions)
            if(svName==theExtension.extensionName)
               return true;
         return false;
      };
      auto const AtLeast=[&](std::uint32_t const uMajor,
         std::uint32_t const uMinor)->bool {
         return VK_API_VERSION_MAJOR(theProperties.apiVersion)>uMajor ||
            (VK_API_VERSION_MAJOR(theProperties.apiVersion)==uMajor &&
             VK_API_VERSION_MINOR(theProperties.apiVersion)>=uMinor);
      };

      VkPhysicalDeviceFeatures theCoreFeatures {};
      fnFeatures(theDevice,&theCoreFeatures);
      VkPhysicalDeviceFeatures2 theFeatures2 {
         .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2
      };
      VkPhysicalDeviceCustomBorderColorFeaturesEXT theBorder {
         .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT
      };
      VkPhysicalDeviceLineRasterizationFeaturesEXT theLine {
         .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_LINE_RASTERIZATION_FEATURES_EXT
      };
      VkPhysicalDeviceScalarBlockLayoutFeatures theScalar {
         .sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SCALAR_BLOCK_LAYOUT_FEATURES
      };
      bool const bCanQueryFeatures2=fnFeatures2!=nullptr;
      if(bCanQueryFeatures2) {
         if(HasExtension("VK_EXT_custom_border_color")) {
            theBorder.pNext=theFeatures2.pNext;
            theFeatures2.pNext=&theBorder;
         }
         if(HasExtension("VK_EXT_line_rasterization")) {
            theLine.pNext=theFeatures2.pNext;
            theFeatures2.pNext=&theLine;
         }
         if(AtLeast(1,2)||HasExtension("VK_EXT_scalar_block_layout")) {
            theScalar.pNext=theFeatures2.pNext;
            theFeatures2.pNext=&theScalar;
         }
         pTrace("SHOWCASE|ZINK_CAPS|vkGetPhysicalDeviceFeatures2|begin");
         fnFeatures2(theDevice,&theFeatures2);
         pTrace("SHOWCASE|ZINK_CAPS|vkGetPhysicalDeviceFeatures2|ok");
      }
      else {
         pTrace("SHOWCASE|ZINK_CAPS|FEATURES2|UNAVAILABLE|"
            "extended features cannot be checked on this ICD");
      }

      std::size_t uMissing21 {};
      std::size_t uMissing30 {};
      std::size_t uMissing31 {};
      std::size_t uMissing32 {};
      std::size_t uMissing33 {};
      auto Core21=[&](std::string_view const svName,bool const bEnabled) {
         Requirement("OpenGL2.1","FEATURE",svName,bEnabled,uMissing21);
      };
      auto Extension21=[&](std::string_view const svName,
         std::uint32_t const uCoreMajor=0U,
         std::uint32_t const uCoreMinor=0U) {
         bool const bEnabled=HasExtension(svName)||
            (uCoreMajor!=0U&&AtLeast(uCoreMajor,uCoreMinor));
         Requirement("OpenGL2.1","EXTENSION",svName,bEnabled,uMissing21);
      };
      Requirement("OpenGL2.1","API","Vulkan>=1.0",
         AtLeast(1,0),uMissing21);
      Core21("logicOp",theCoreFeatures.logicOp!=VK_FALSE);
      Core21("fillModeNonSolid",theCoreFeatures.fillModeNonSolid!=VK_FALSE);
      Core21("alphaToOne",theCoreFeatures.alphaToOne!=VK_FALSE);
      Core21("shaderClipDistance",theCoreFeatures.shaderClipDistance!=VK_FALSE);

      // Mesa 26.2.1 release documentation, not the moving latest branch.
      Extension21("VK_KHR_maintenance1",1,1);
      Extension21("VK_KHR_maintenance5",1,4);
      Extension21("VK_KHR_create_renderpass2",1,2);
      Extension21("VK_KHR_imageless_framebuffer",1,2);
      Extension21("VK_KHR_timeline_semaphore",1,2);
      Extension21("VK_EXT_custom_border_color");
      Extension21("VK_EXT_provoking_vertex");
      Extension21("VK_EXT_line_rasterization");
      Extension21("VK_KHR_swapchain_mutable_format");
      Extension21("VK_EXT_border_color_swizzle");
      Extension21("VK_KHR_descriptor_update_template",1,1);

      if(bCanQueryFeatures2) {
         Core21("customBorderColorWithoutFormat",
            theBorder.customBorderColorWithoutFormat!=VK_FALSE);
         Core21("rectangularLines",theLine.rectangularLines!=VK_FALSE);
         Core21("bresenhamLines",theLine.bresenhamLines!=VK_FALSE);
         Core21("smoothLines",theLine.smoothLines!=VK_FALSE);
         Core21("stippledRectangularLines",
            theLine.stippledRectangularLines!=VK_FALSE);
         Core21("stippledBresenhamLines",
            theLine.stippledBresenhamLines!=VK_FALSE);
         Core21("stippledSmoothLines",theLine.stippledSmoothLines!=VK_FALSE);
         Core21("scalarBlockLayout",theScalar.scalarBlockLayout!=VK_FALSE);
      }

      auto const ProfileRequirement=[&](
         std::string_view const svProfile,
         std::string_view const svKind,std::string_view const svName,
         bool const bEnabled,std::size_t& uMissing) {
         Requirement(svProfile,svKind,svName,bEnabled,uMissing);
      };
      ProfileRequirement("OpenGL3.0","FEATURE","independentBlend",
         theCoreFeatures.independentBlend!=VK_FALSE,uMissing30);
      ProfileRequirement("OpenGL3.0","EXTENSION","VK_EXT_transform_feedback",
         HasExtension("VK_EXT_transform_feedback"),uMissing30);
      ProfileRequirement("OpenGL3.0","EXTENSION","VK_EXT_conditional_rendering",
         HasExtension("VK_EXT_conditional_rendering"),uMissing30);
      ProfileRequirement("OpenGL3.1","LIMIT","maxPerStageDescriptorSamplers>=16",
         theProperties.limits.maxPerStageDescriptorSamplers>=16U,uMissing31);
      ProfileRequirement("OpenGL3.2","FEATURE","depthClamp",
         theCoreFeatures.depthClamp!=VK_FALSE,uMissing32);
      ProfileRequirement("OpenGL3.2","FEATURE","geometryShader",
         theCoreFeatures.geometryShader!=VK_FALSE,uMissing32);
      ProfileRequirement("OpenGL3.2","FEATURE",
         "shaderTessellationAndGeometryPointSize",
         theCoreFeatures.shaderTessellationAndGeometryPointSize!=VK_FALSE,
         uMissing32);
      ProfileRequirement("OpenGL3.2","EXTENSION","VK_EXT_depth_clip_enable",
         HasExtension("VK_EXT_depth_clip_enable"),uMissing32);
      ProfileRequirement("OpenGL3.3","FEATURE","dualSrcBlend",
         theCoreFeatures.dualSrcBlend!=VK_FALSE,uMissing33);
      ProfileRequirement("OpenGL3.3","LIMIT","timestampComputeAndGraphics",
         theProperties.limits.timestampComputeAndGraphics!=VK_FALSE,uMissing33);
      ProfileRequirement("OpenGL3.3","EXTENSION",
         "VK_EXT_vertex_attribute_divisor",
         HasExtension("VK_EXT_vertex_attribute_divisor"),uMissing33);

      auto const CheckFormat=[&](std::string_view const svProfile,
         VkFormat const eFormat,std::string_view const svName,
         VkFormatFeatureFlags const uRequired,bool const bBuffer,
         std::size_t& uMissing) {
         VkFormatProperties theFormat {};
         fnFormat(theDevice,eFormat,&theFormat);
         VkFormatFeatureFlags const uAvailable=bBuffer?
            theFormat.bufferFeatures:theFormat.optimalTilingFeatures;
         Requirement(svProfile,"FORMAT",svName,
            (uAvailable&uRequired)==uRequired,uMissing);
      };
      CheckFormat("OpenGL3.0",VK_FORMAT_D32_SFLOAT,"D32_SFLOAT_DEPTH",
         VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT,false,uMissing30);
      CheckFormat("OpenGL3.0",VK_FORMAT_D32_SFLOAT_S8_UINT,
         "D32_SFLOAT_S8_UINT_DEPTH_SAMPLED",
         VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT|
            VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT,false,uMissing30);
      CheckFormat("OpenGL3.0",VK_FORMAT_B10G11R11_UFLOAT_PACK32,
         "B10G11R11_UFLOAT_COLOR",
         VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT,false,uMissing30);
      static constexpr std::array<std::pair<VkFormat,char const*>,7>
         arrVertexFormats {{
            {VK_FORMAT_A2R10G10B10_UNORM_PACK32,"A2R10G10B10_UNORM"},
            {VK_FORMAT_A2B10G10R10_SNORM_PACK32,"A2B10G10R10_SNORM"},
            {VK_FORMAT_A2R10G10B10_SNORM_PACK32,"A2R10G10B10_SNORM"},
            {VK_FORMAT_A2B10G10R10_USCALED_PACK32,"A2B10G10R10_USCALED"},
            {VK_FORMAT_A2R10G10B10_USCALED_PACK32,"A2R10G10B10_USCALED"},
            {VK_FORMAT_A2B10G10R10_SSCALED_PACK32,"A2B10G10R10_SSCALED"},
            {VK_FORMAT_A2R10G10B10_SSCALED_PACK32,"A2R10G10B10_SSCALED"}
         }};
      for(auto const& [eFormat,szName]:arrVertexFormats)
         CheckFormat("OpenGL3.3",eFormat,szName,
            VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT,true,uMissing33);

      std::size_t const uAllMissing=uMissing21+uMissing30+
         uMissing31+uMissing32+uMissing33;
      pTrace(std::format(
         "SHOWCASE|ZINK_CAPS|SUMMARY|vendor={}|mesa=26.2.1|"
         "gl21_missing={}|gl30_missing={}|gl31_missing={}|"
         "gl32_missing={}|gl33_missing={}|total_missing={}|"
         "extended_features_checked={}",
         svVendor,uMissing21,uMissing30,uMissing31,uMissing32,
         uMissing33,uAllMissing,bCanQueryFeatures2?"true":"false"));
      pTrace(std::format(
         "SHOWCASE|ZINK_CAPS|RESULT|INVENTORIED|vendor={}|"
         "subset_missing={}|status=not_a_complete_zink_conformance_test",
         svVendor,uAllMissing));
      return true;
   }
};

/**
\brief Runs an optional, physical-device-only Vulkan capabilities inventory.
\details Hardware absence and unsupported features are diagnostic outcomes.
\param svVendor Requested vendor: intel or nvidia.
\param fnTrace Synchronous diagnostic callback.
\returns True after inventory, regardless of device capability.
\throw std::exception On API or probe infrastructure failures only.
*/
[[nodiscard]] inline bool ProbeManagedZinkCapabilities(
   std::string_view const svVendor,
   VulkanZinkCapabilities::TraceCallback const fnTrace) {
   VulkanZinkCapabilities const theProbe {fnTrace};
   return theProbe.Run(svVendor);
}

} // namespace adecc::graphics
